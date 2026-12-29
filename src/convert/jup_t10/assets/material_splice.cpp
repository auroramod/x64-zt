#include <std_include.hpp>

#include "../include.hpp"
#include "material_splice.hpp"

namespace zonetool::jup::converter::t10::material
{
	namespace
	{
		constexpr std::string_view zero = "0.000000e+00";
		constexpr std::string_view one = "1.000000e+00";
		constexpr auto constant_size = 16u;
		constexpr auto texture_size = 4u;
		constexpr auto source_buffer = 39;
		constexpr auto target_buffer = 38;
		constexpr auto texture_table = 3;

		using dxil::function_text;
		using dxil::instruction;

		struct material_address
		{
			unsigned int offset;
			bool layered;
		};

		using address_map = std::map<const instruction*, material_address>;

		[[noreturn]] void unsupported(const std::string& what)
		{
			throw std::runtime_error(what);
		}

		std::optional<unsigned int> parse_index(const std::string_view text)
		{
			unsigned int value{};
			const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc{} && result.ptr == text.data() + text.size() ? std::optional(value) : std::nullopt;
		}

		const buffer_entry& find_entry(const buffer_layout& layout, const unsigned int offset)
		{
			const auto entry = std::ranges::find_if(layout.entries, [&](const buffer_entry& candidate)
			{
				return offset >= candidate.offset && offset < candidate.offset + (candidate.texture ? texture_size : constant_size);
			});

			if (entry == layout.entries.end())
			{
				unsupported(std::format("material offset {}", offset));
			}

			return *entry;
		}

		unsigned int get_offset(const buffer_layout& layout, const bool texture, const unsigned char slot)
		{
			const auto entry = std::ranges::find_if(layout.entries, [&](const buffer_entry& candidate) { return candidate.texture == texture && candidate.slot == slot; });
			if (entry == layout.entries.end())
			{
				unsupported(std::format("the donor has no {} slot {}", texture ? "texture" : "constant", slot));
			}

			return entry->offset;
		}

		dxil::value_set find_handles(const function_text& function, const int space, const int lower_bound)
		{
			dxil::value_set ranges;
			for (const auto& [binding, range] : dxil::read_bindings(function.footer))
			{
				if (binding.type == dxil::resource_class_srv && binding.space == space && binding.lower_bound == lower_bound)
				{
					ranges.emplace(std::to_string(range));
				}
			}

			dxil::value_set handles;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.is_call("createHandle") && entry.argument(1) == "0" && ranges.contains(std::string(entry.argument(2))))
				{
					handles.emplace(entry.result);
				}
			});

			return handles;
		}

		std::optional<material_address> read_address(const function_text& function, const std::string& value, dxil::value_set& visited)
		{
			const auto* entry = function.find(value);
			if (!entry)
			{
				const auto offset = parse_index(value);
				return offset ? std::optional(material_address{*offset, false}) : std::nullopt;
			}

			if (entry->operation.starts_with("loadInput"))
			{
				return material_address{0, false};
			}

			if (entry->operation.starts_with("bufferLoad."))
			{
				return material_address{0, false};
			}

			if (entry->operation == "extractvalue")
			{
				return read_address(function, std::string(entry->argument(0)), visited);
			}

			if (entry->operation == "mul" || entry->operation == "phi" || entry->operation == "shl")
			{
				return material_address{0, true};
			}

			if (entry->operation == "select")
			{
				const auto left = read_address(function, std::string(entry->argument(1)), visited);
				const auto right = read_address(function, std::string(entry->argument(2)), visited);
				return left && right && left->offset == right->offset && left->layered == right->layered ? left : std::nullopt;
			}

			if ((entry->operation != "add" && entry->operation != "or") || !visited.emplace(value).second)
			{
				return std::nullopt;
			}

			const auto left = read_address(function, std::string(entry->argument(0)), visited);
			const auto right = read_address(function, std::string(entry->argument(1)), visited);
			return left && right ? std::optional(material_address{left->offset + right->offset, left->layered || right->layered}) : std::nullopt;
		}

		address_map find_addresses(const function_text& function, const int buffer_register)
		{
			address_map addresses;
			const auto handles = find_handles(function, 1, buffer_register);
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (!entry.operation.starts_with("bufferLoad.") || !handles.contains(std::string(entry.argument(1))))
				{
					return;
				}

				dxil::value_set visited;
				const auto address = read_address(function, std::string(entry.argument(2)), visited);
				if (!address)
				{
					unsupported("the shader has a different material address");
				}

				addresses.emplace(&entry, *address);
			});

			return addresses;
		}

		void add_slots(material_slots& slots, const buffer_layout& layout, const material_address& address)
		{
			if (address.offset < layout.header_size)
			{
				return;
			}

			for (auto offset = address.offset; offset < (address.layered ? layout.size : address.offset + 1); offset += layout.stride)
			{
				const auto& entry = find_entry(layout, offset);
				(entry.texture ? slots.textures : slots.constants).emplace(entry.slot);
			}
		}

		material_slots read_slots(const function_text& function, const int buffer_register, const buffer_layout& layout,
			const std::function<bool(const instruction&)>& is_used)
		{
			material_slots slots;
			for (const auto& [entry, address] : find_addresses(function, buffer_register))
			{
				if (is_used(*entry))
				{
					add_slots(slots, layout, address);
				}
			}

			return slots;
		}

		std::vector<const instruction*> find_merge(const function_text& function, const std::size_t mask_block)
		{
			constexpr auto minimum_values = 11;
			for (auto block = mask_block + 1; block-- > 0;)
			{
				std::vector<const instruction*> values;
				for (const auto& entry : function.blocks[block].instructions)
				{
					if (entry.operation == "phi" && entry.body.starts_with("phi float "))
					{
						values.emplace_back(&entry);
					}
				}

				if (values.size() >= minimum_values)
				{
					return values;
				}
			}

			return {};
		}

		bool has_metal_use(const function_text& function, const instruction* entry)
		{
			return std::ranges::any_of(dxil::find_users(function, entry->result), [](const instruction* user) { return user->body.contains("0xBFB99999A0000000"); });
		}

		std::vector<const instruction*> find_object_merge(const function_text& function)
		{
			constexpr auto minimum_values = 18u;
			for (const auto& block : function.blocks | std::views::reverse)
			{
				std::vector<const instruction*> merge;
				for (const auto& entry : block.instructions)
				{
					if (entry.body.starts_with("phi float "))
					{
						merge.emplace_back(&entry);
					}
				}

				if (merge.size() >= minimum_values && std::ranges::any_of(merge, [&](const instruction* entry) { return has_metal_use(function, entry); }))
				{
					return merge;
				}
			}

			unsupported("the shader has no object surface");
		}

		std::optional<object_surface> find_object_surface(const function_text& function)
		{
			auto has_decal_mask = false;
			dxil::for_each_instruction(function, [&](const instruction& entry) { has_decal_mask |= entry.operation == "and" && entry.argument(1) == "1023"; });
			if (has_decal_mask)
			{
				return std::nullopt;
			}

			object_surface surface{};
			surface.merge = find_object_merge(function);
			surface.block = surface.merge.front()->block;
			std::ranges::transform(surface.merge, std::back_inserter(surface.values), &instruction::result);
			const auto dominators = function.read_dominators();
			while (true)
			{
				std::vector<const instruction*> entries;
				std::ranges::transform(surface.values, std::back_inserter(entries), [&](const std::string& value) { return function.find(value); });
				if (!std::ranges::all_of(entries, [&](const instruction* entry) { return entry && entry->operation == "phi" && entry->block == surface.block; }))
				{
					return surface;
				}

				const auto& inputs = entries.front()->inputs;
				const auto find_block = [&](const std::string& name) { return static_cast<std::size_t>(std::ranges::find(function.blocks, name, &dxil::basic_block::name) - function.blocks.begin()); };
				const auto input = std::ranges::find_if(inputs, [&](const dxil::phi_input& entry) { return dominators[surface.block][find_block(entry.block)]; });
				if (input == inputs.end())
				{
					unsupported("the object surface has no undecorated value");
				}

				const auto name = input->block;
				std::ranges::transform(entries, surface.values.begin(), [&](const instruction* entry) { return std::ranges::find(entry->inputs, name, &dxil::phi_input::block)->value; });
				surface.block = find_block(name);
			}
		}

		surface_field find_object_field(const function_text& function, const instruction& entry)
		{
			const auto users = dxil::find_users(function, entry.result);
			const auto count = [&](const std::string_view operation) { return std::ranges::count(users, operation, &instruction::operation); };
			if (count("fadd") == 2)
			{
				return surface_normal_x;
			}

			if (users.size() == 1 && count("fadd") == 1)
			{
				return surface_emissive_red;
			}

			if (count("fmul") == 1 && count("phi") == 1)
			{
				return surface_unknown16;
			}

			return std::ranges::any_of(users, [](const instruction* user) { return user->body.contains("1.270000e+02"); }) ? surface_unknown19 : surface_red;
		}

		surface_values read_object_surface(const function_text& function, const object_surface& object)
		{
			const auto& [block, merge, values] = object;
			const auto metal = static_cast<std::size_t>(std::ranges::find_if(merge, [&](const instruction* entry) { return has_metal_use(function, entry); }) - merge.begin());
			if (metal % 3 || metal + 8 > values.size())
			{
				unsupported("the shader has a different object surface");
			}

			surface_values surface;
			for (std::size_t i = 0; i < metal; i += 3)
			{
				const auto field = find_object_field(function, *merge[i]);
				if (!surface[field].empty())
				{
					unsupported("two object surface fields have the same use");
				}

				std::copy_n(values.begin() + static_cast<std::ptrdiff_t>(i), field == surface_normal_x ? 1 : 3, surface.begin() + field);
			}

			if (surface[surface_normal_x].empty() || surface[surface_red].empty() || surface[surface_emissive_red].empty())
			{
				unsupported("the object surface has no normal, albedo or emissive");
			}

			surface[surface_metal] = values[metal];
			surface[surface_gloss] = values[metal + 2];
			surface[surface_occlusion] = values[metal + 3];
			surface[surface_unknown11] = values[metal + 4];
			surface[surface_unknown12] = values[metal + 5];
			surface[surface_luminance] = values.back();

			return surface;
		}

		std::string find_merge_value(const function_text& function, const std::vector<const instruction*>& merge, const std::string& value)
		{
			std::set<std::string> found;
			dxil::value_set visited;
			std::vector pending{value};
			while (!pending.empty())
			{
				const auto current = pending.back();
				pending.pop_back();
				const auto* entry = function.find(current);
				if (!entry || !visited.emplace(current).second)
				{
					continue;
				}

				if (std::ranges::contains(merge, entry))
				{
					found.emplace(current);
				}
				else if (entry->block >= merge.front()->block)
				{
					pending.insert(pending.end(), entry->operands.begin(), entry->operands.end());
				}
			}

			if (found.size() != 1)
			{
				unsupported("a surface value has more than one source");
			}

			return *found.begin();
		}

		bool is_prelude_store(const function_text& function, const dxil::code_slice& prelude, const instruction& entry)
		{
			const auto* pointer = function.find(entry.operands.back());
			return pointer && prelude.values.contains(pointer->operation == "getelementptr" ? pointer->operands.front() : pointer->result);
		}

		void find_lighting_prelude(lighting_shader& shader, const std::size_t merge_block)
		{
			const auto& function = *shader.function;
			const auto splice = std::pair(merge_block, shader.position);
			const auto is_before = [&](const instruction& entry) { return std::pair(entry.block, entry.position) < splice; };

			dxil::value_set roots;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (is_before(entry))
				{
					if (entry.result.empty() && entry.operation != "br" && entry.operation != "switch" && entry.operation != "store")
					{
						unsupported("the donor material has a side effect: " + entry.operation);
					}

					return;
				}

				for (const auto& operand : entry.operands)
				{
					const auto* value = function.find(operand);
					if (value && is_before(*value) && !std::ranges::contains(shader.surface, operand))
					{
						roots.emplace(operand);
					}
				}
			});

			while (true)
			{
				shader.prelude = dxil::slice_block(function, merge_block, {roots.begin(), roots.end()});
				const auto count = roots.size();
				dxil::for_each_instruction(function, [&](const instruction& entry)
				{
					if (is_before(entry) && entry.operation == "store" && is_prelude_store(function, shader.prelude, entry))
					{
						roots.insert(entry.operands.begin(), entry.operands.end());
					}
				});

				if (roots.size() == count)
				{
					break;
				}
			}
		}

		bool is_vector(const std::vector<const instruction*>& merge, const std::vector<std::string>& values, const std::size_t first)
		{
			if (first + 3 > values.size())
			{
				return false;
			}

			const auto begin = std::ranges::find(merge, values[first], &instruction::result);
			return merge.end() - begin >= 3 && begin[1]->result == values[first + 1] && begin[2]->result == values[first + 2];
		}

		class surface_reader
		{
		public:
			surface_reader(const std::vector<std::string>& values_) : values(values_)
			{
				if (this->values.size() < 18)
				{
					unsupported("the shader has no surface values");
				}

				const auto forward = this->values[this->values.size() - 5] == zero;
				this->reversed = this->values[4] == zero;
				if (forward && this->reversed)
				{
					this->reversed = this->values.front() != zero && this->values.back() == zero;
				}
				else if (forward == this->reversed)
				{
					unsupported("the shader has a different surface order");
				}
			}

			std::size_t peek(const std::size_t size) const
			{
				const auto end = this->used + size;
				return end > this->values.size() ? this->values.size() : this->reversed ? this->used : this->values.size() - end;
			}

			void read(surface_values& surface, const std::size_t field, const std::size_t size)
			{
				const auto first = this->peek(size);
				if (first == this->values.size())
				{
					unsupported("the shader has too few surface values");
				}

				std::copy_n(this->values.begin() + static_cast<std::ptrdiff_t>(first), size, surface.begin() + static_cast<std::ptrdiff_t>(field));
				this->used += size;
			}

			void skip(const std::size_t size)
			{
				this->used += size;
			}

			std::string next() const
			{
				const auto first = this->peek(1);
				return first == this->values.size() ? std::string{} : this->values[first];
			}

			const std::vector<std::string>& data() const
			{
				return this->values;
			}

		private:
			std::vector<std::string> values;
			std::size_t used{};
			bool reversed{};
		};

		std::string read_base_surface(surface_reader& reader, surface_values& surface)
		{
			reader.read(surface, surface_red, 3);
			reader.read(surface, surface_metal, 1);
			reader.skip(1);
			reader.read(surface, surface_gloss, 1);
			reader.read(surface, surface_occlusion, 1);
			const auto world_normal = reader.data()[reader.peek(3)];
			reader.skip(3);
			reader.read(surface, surface_emissive_red, 3);
			return world_normal;
		}

		std::string read_material_surface(surface_values& surface, const std::vector<std::string>& values)
		{
			surface_reader reader(values);
			const auto world_normal = read_base_surface(reader, surface);
			if (values.size() >= 21)
			{
				reader.read(surface, surface_unknown16, 3);
			}

			reader.read(surface, surface_unknown11, 1);
			reader.read(surface, surface_unknown12, 1);
			if (values.size() >= 24)
			{
				reader.read(surface, surface_unknown19, 3);
			}

			reader.read(surface, surface_luminance, 1);
			reader.read(surface, surface_thickness, 1);
			return world_normal;
		}

		void find_material_surface(material_shader& shader)
		{
			const auto& function = *shader.function;
			const auto object = find_object_surface(function);
			const auto mask_block = object ? object->block : dxil::find_decal_mask_block(function);
			std::string world_normal;
			if (object)
			{
				shader.surface = read_object_surface(function, *object);
				world_normal = shader.surface[surface_normal_x];
			}
			else
			{
				world_normal = read_material_surface(shader.surface, dxil::read_surface_values(function, mask_block));
			}

			shader.surface[surface_coverage] = dxil::find_coverage(function, mask_block);
			if (shader.surface[surface_coverage].empty())
			{
				shader.surface[surface_coverage] = one;
			}

			const auto reach = dxil::collect_values(function, {world_normal});
			const instruction* normal = nullptr;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.block <= mask_block && reach.contains(entry.result) && dxil::is_normal_length(function, entry))
				{
					normal = &entry;
				}
			});

			if (!normal)
			{
				unsupported("the material has no tangent normal");
			}

			shader.surface[surface_normal_x] = normal->arguments.at(1);
			shader.surface[surface_normal_y] = normal->arguments.at(2);
		}

		bool has_user(const function_text& function, const instruction* entry, const std::string_view text)
		{
			return std::ranges::any_of(dxil::find_users(function, entry->result), [&](const instruction* user) { return user->body.contains(text); });
		}

		void read_layer_values(const function_text& function, const std::vector<const instruction*>& merge, surface_values& surface)
		{
			for (const auto* entry : merge)
			{
				if (std::ranges::contains(surface, entry->result))
				{
					continue;
				}

				auto field = surface_layer_luminance;
				if (entry == merge.back())
				{
					field = surface_wetness;
				}
				else if (has_user(function, entry, "@dx.op.binary.f32(i32 35, float -1.000000e+00"))
				{
					field = surface_puddle_edge;
				}

				if (!surface[field].empty())
				{
					unsupported("the lighting shader has an unknown surface value");
				}

				surface[field] = entry->result;
			}

			const auto* luminance = function.find(surface[surface_luminance]);
			if (!luminance || !std::ranges::contains(luminance->operands, surface[surface_layer_luminance]) || surface[surface_wetness].empty()
				|| !has_user(function, merge.back(), "0x3F70101020000000"))
			{
				unsupported("the lighting shader has a different luminance or wetness");
			}
		}

		surface_field find_object_lighting_field(const function_text& function, const instruction& entry)
		{
			const auto users = dxil::find_users(function, entry.result);
			const auto count = [&](const std::string_view operation) { return std::ranges::count(users, operation, &instruction::operation); };
			if (users.size() == 1 && count("fadd") == 1)
			{
				return surface_emissive_red;
			}

			if (users.size() == 2 && count("fmul") == 1 && count("phi") == 1)
			{
				return surface_unknown16;
			}

			return count("fsub") ? surface_sheen_red : surface_red;
		}

		void read_object_lighting(const function_text& function, const object_surface& object, const std::vector<const instruction*>& merge,
			surface_values& surface)
		{
			for (std::size_t i = 0; i < object.merge.size(); i++)
			{
				const auto value = std::ranges::find(merge, object.values[i], &instruction::result) - merge.begin();
				if (value == static_cast<std::ptrdiff_t>(merge.size()))
				{
					continue;
				}

				if (has_metal_use(function, object.merge[i]))
				{
					surface[surface_metal] = merge[value]->result;
				}
				else if (surface[surface_metal].empty() && value >= 2 && value % 3 == 2)
				{
					const auto field = find_object_lighting_field(function, *object.merge[i]);
					if (value + 2 >= static_cast<std::ptrdiff_t>(merge.size()) || !surface[field].empty())
					{
						unsupported("two object surface fields have the same use");
					}

					for (auto component = 0; component < 3; component++)
					{
						surface[field + component] = merge[value + component]->result;
					}
				}
			}

			const auto has_color = [&](const surface_field field) { return !surface[field].empty(); };
			auto entry = std::ranges::find(merge, surface[surface_metal], &instruction::result);
			const auto has_unknown16 = has_color(surface_unknown16);
			if (!has_color(surface_red) || !has_color(surface_emissive_red) || !has_color(surface_sheen_red) || entry == merge.end()
				|| entry - merge.begin() != (has_unknown16 ? 14 : 11))
			{
				unsupported("the shader has a different object surface");
			}

			const auto scalar_count = merge.end() - entry;
			std::vector<surface_field> fields{surface_metal, surface_coverage, surface_gloss, surface_occlusion, surface_sheen_exponent};
			if (has_unknown16)
			{
				fields.emplace_back(surface_unknown11);
			}

			if (scalar_count > 6)
			{
				fields.insert(fields.end(), {surface_unknown12, surface_layer_luminance});
			}

			fields.emplace_back(surface_wetness);
			if (static_cast<std::size_t>(scalar_count) != fields.size() || std::ranges::contains(object.values, merge.back()->result))
			{
				unsupported("the shader has a different object surface");
			}

			for (const auto field : fields)
			{
				surface[field] = (*entry++)->result;
			}
		}

		void read_decal_lighting(const function_text& function, const std::vector<const instruction*>& merge, const std::size_t mask_block,
			surface_values& surface)
		{
			surface_reader reader(dxil::read_surface_values(function, mask_block));
			read_base_surface(reader, surface);
			for (auto i = 0; i < 3; i++)
			{
				surface[surface_emissive_red + i] = find_merge_value(function, merge, surface[surface_emissive_red + i]);
			}

			const auto next_is_vector = [&] { return is_vector(merge, reader.data(), reader.peek(3)); };
			if (next_is_vector())
			{
				reader.read(surface, surface_unknown16, 3);
			}

			reader.read(surface, surface_sheen_exponent, 1);
			if (!next_is_vector())
			{
				unsupported("the lighting shader has no sheen color");
			}

			reader.read(surface, surface_sheen_red, 3);
			std::vector<std::string> scalars;
			while (std::ranges::contains(merge, reader.next(), &instruction::result) && !next_is_vector())
			{
				scalars.emplace_back(reader.next());
				reader.skip(1);
			}

			if (scalars.size() > 2)
			{
				unsupported("the lighting shader has an unknown surface value");
			}

			if (!scalars.empty())
			{
				surface[surface_unknown12] = scalars.back();
			}

			if (scalars.size() == 2)
			{
				surface[surface_unknown11] = scalars.front();
			}

			if (next_is_vector())
			{
				reader.read(surface, surface_unknown19, 3);
			}

			reader.read(surface, surface_luminance, 1);
			reader.read(surface, surface_thickness, 1);

			const auto metal = std::ranges::find(merge, surface[surface_metal], &instruction::result) - merge.begin();
			surface[surface_coverage] = merge.at(static_cast<std::size_t>(metal) + 1)->result;
			read_layer_values(function, merge, surface);
		}

		void find_lighting_surface(lighting_shader& shader)
		{
			const auto& function = *shader.function;
			const auto object = find_object_surface(function);
			const auto mask_block = object ? object->block : dxil::find_decal_mask_block(function);
			const auto merge = find_merge(function, mask_block);
			if (merge.empty())
			{
				unsupported("the lighting shader has no surface merge");
			}

			auto& surface = shader.surface;
			surface[surface_normal_x] = merge[0]->result;
			surface[surface_normal_y] = merge[1]->result;
			if (object)
			{
				read_object_lighting(function, *object, merge, surface);
			}
			else
			{
				read_decal_lighting(function, merge, mask_block, surface);
			}

			shader.position = merge.back()->position + 1;
			for (const auto& entry : function.blocks[merge.front()->block].instructions)
			{
				if (entry.body.starts_with("phi i32 "))
				{
					if (!surface[surface_type].empty())
					{
						unsupported("the lighting shader has two surface types");
					}

					surface[surface_type] = entry.result;
					shader.position = std::max(shader.position, entry.position + 1);
				}
			}

			std::set<std::string> found;
			for (const auto& value : surface)
			{
				if (!value.empty() && !found.emplace(value).second)
				{
					unsupported("two surface fields have the same value");
				}
			}

			find_lighting_prelude(shader, merge.front()->block);
		}

		dxil::resource_slot get_target_binding(const dxil::resource_binding& binding)
		{
			if (binding.type == dxil::resource_class_uav)
			{
				unsupported("the material writes a resource");
			}

			if (binding.type != dxil::resource_class_srv)
			{
				return {binding.space, binding.lower_bound};
			}

			static const std::map<std::pair<int, int>, dxil::resource_slot> registers
			{
				{{1, 39}, {1, 38}}, {{1, 45}, {1, 44}}, {{1, 51}, {1, 52}}, {{1, 52}, {1, 53}}, {{1, 53}, {1, 54}}, {{1, 54}, {1, 55}},
				{{2, 68}, {2, 77}}, {{3, 0}, {3, 0}}, {{4, 0}, {4, 0}}, {{7, 0}, {8, 0}},
			};

			const auto entry = registers.find({binding.space, binding.lower_bound});
			if (entry == registers.end())
			{
				unsupported(std::format("resource t{},space{}", binding.lower_bound, binding.space));
			}

			return entry->second;
		}

		std::pair<int, int> get_target_constant(const int buffer, const int row, const int component)
		{
			if (buffer == 2 && (row == 5 || (row >= 7 && row <= 9)))
			{
				return {row, component};
			}

			static const std::map<int, int> rows{{4, 4}, {18, 22}, {19, 23}, {110, 131}, {111, 132}, {112, 133}, {254, 308}, {398, 450}};
			const auto entry = rows.find(row);
			if (buffer == 3 && entry != rows.end())
			{
				return {entry->second, component};
			}

			if (buffer == 3 && row == 361 && component == 3)
			{
				return {413, 2};
			}

			unsupported(std::format("scene constant cb{}[{}].{}", buffer, row, "xyzw"[component]));
		}

		std::string replace_operand(const std::string& text, const std::string& operand, const std::string& replacement)
		{
			const auto position = text.rfind(operand);
			return text.substr(0, position) + replacement + text.substr(position + operand.size());
		}

		std::optional<std::size_t> find_dead_join(const dxil::code_slice& code, const std::size_t block)
		{
			const auto join = code.joins.find(block);
			return join == code.joins.end() || code.live_branches.contains(block) ? std::nullopt : std::optional(join->second);
		}

		class shader_writer
		{
		public:
			shader_writer(const material_shader& material_, const lighting_shader& lighting_, const slot_route& route_)
				: material(material_), lighting(lighting_), route(route_),
				addresses(find_addresses(*material_.function, source_buffer)), bindings(dxil::read_bindings(lighting_.function->footer))
			{
				for (const auto& [binding, range] : dxil::read_bindings(material_.function->footer))
				{
					this->ranges.emplace(std::pair(static_cast<int>(binding.type), range), binding);
				}
			}

			std::string write()
			{
				const auto surface = this->write_material();
				const auto body = this->write_lighting(surface);
				const auto& function = *this->lighting.function;
				return function.header.substr(function.header.find("target datalayout")) + dxil::copy_types(*this->material.function, function)
					+ function.definition + "\n" + body + "}\n\n" + dxil::copy_declarations(*this->material.function, function, this->operations)
					+ function.footer;
			}

		private:
			const material_shader& material;
			const lighting_shader& lighting;
			const slot_route& route;
			address_map addresses;
			std::vector<std::pair<dxil::resource_binding, std::int32_t>> bindings;
			std::map<std::pair<int, int>, dxil::resource_binding> ranges;
			std::set<std::string> operations;
			std::map<std::string, std::string> last_labels;
			std::string label;

			static std::string material_name(const std::string& value)
			{
				return value.starts_with('%') ? "%m" + value.substr(1) : value;
			}

			static std::string lighting_name(const std::string& value)
			{
				return "%d" + value.substr(1);
			}

			const std::pair<dxil::resource_binding, std::int32_t>& find_binding(const dxil::resource_class type, const std::optional<std::int32_t> kind, const dxil::resource_slot& slot) const
			{
				const auto bound = std::ranges::find_if(this->bindings, [&](const auto& binding)
				{
					return binding.first.type == type && (!kind || binding.first.kind == *kind) && binding.first.space == slot.space
						&& binding.first.lower_bound == slot.lower_bound;
				});

				if (bound == this->bindings.end())
				{
					unsupported(std::format("the lighting shader has no resource {}:{},space{}", static_cast<int>(type), slot.lower_bound, slot.space));
				}

				return *bound;
			}

			std::string write_buffer_handle(const std::string& name, const dxil::resource_class type, const dxil::resource_slot& slot) const
			{
				return std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 {}, i32 {}, i32 {}, i1 false)\n", name,
					static_cast<int>(type), this->find_binding(type, {}, slot).second, slot.lower_bound);
			}

			std::string write_texture_index(const std::string& name, const std::string& index) // stock texture index remap
			{
				const auto entry = this->label;
				this->label = std::format("{}.ready", name.substr(1));
				return std::format("  {0}.row = call %dx.types.CBufRet.i32 @dx.op.cbufferLoadLegacy.i32(i32 59, %dx.types.Handle %material.scene, i32 453)\n"
					"  {0}.limit = extractvalue %dx.types.CBufRet.i32 {0}.row, 2\n"
					"  {0}.valid = icmp ult i32 {1}, {0}.limit\n"
					"  br i1 {0}.valid, label {0}.ready, label {0}.invalid\n\n{2}.invalid:\n"
					"  {0}.state = extractvalue %dx.types.CBufRet.i32 {0}.row, 3\n"
					"  {0}.remapped = icmp slt i32 {0}.state, 0\n"
					"  br i1 {0}.remapped, label {0}.remap, label {0}.ready\n\n{2}.remap:\n"
					"  {0}.step = and i32 {0}.state, 2147483647\n"
					"  {0}.empty = icmp eq i32 {1}, 0\n"
					"  br i1 {0}.empty, label {0}.ready, label {0}.loop\n\n{2}.loop:\n"
					"  {0}.key = phi i32 [ {0}.next, {0}.loop ], [ {1}, {0}.remap ]\n"
					"  {0}.sum = phi i32 [ {0}.added, {0}.loop ], [ 0, {0}.remap ]\n"
					"  {0}.next = xor i32 {0}.sum, {0}.key\n"
					"  {0}.added = add i32 {0}.sum, {0}.step\n"
					"  {0}.done = icmp eq i32 {0}.added, {0}.next\n"
					"  br i1 {0}.done, label {0}.ready, label {0}.loop\n\n{2}.ready:\n"
					"  {0}.index = phi i32 [ {1}, %{3} ], [ 0, {0}.invalid ], [ 0, {0}.remap ], [ {0}.next, {0}.loop ]\n",
					name, index, name.substr(1), entry);
			}

			std::string write_handle(const instruction& entry)
			{
				const auto type = parse_index(entry.argument(1)).value();
				const auto range = parse_index(entry.argument(2)).value();
				const auto& source = this->ranges.at({static_cast<int>(type), static_cast<int>(range)});
				const auto target = get_target_binding(source);
				const auto& bound = this->find_binding(source.type, source.kind, target);
				const auto name = material_name(entry.result);
				const auto index = parse_index(entry.argument(3));
				auto address = index ? std::to_string(*index - source.lower_bound + target.lower_bound) : material_name(std::string(entry.argument(3)));
				std::string text;
				if (!index && target.space == texture_table)
				{
					text = this->write_texture_index(name, address);
					address = name + ".index";
				}

				return text + std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 {}, i32 {}, i32 {}, i1 {})\n", name, type, bound.second,
					address, entry.argument(4));
			}

			std::string write_input(const instruction& entry, const std::string& text) const
			{
				const auto& name = this->material.inputs.at(parse_index(entry.argument(1)).value()).name;
				const auto component = parse_index(entry.argument(3)).value();
				const auto target = std::ranges::find(this->lighting.inputs, name, &dxil::signature_element::name);
				if (target == this->lighting.inputs.end() || component >= target->mask.size())
				{
					unsupported(std::format("the lighting shader has no input {}.{}", name, component));
				}

				return std::format("{}(i32 4, i32 {}, i32 0, i8 {}, i32 undef)", text.substr(0, text.find('(')), target - this->lighting.inputs.begin(), component);
			}

			const instruction* find_constant_load(const instruction& entry) const
			{
				const auto* load = entry.operation == "extractvalue" ? this->material.function->find(std::string(entry.argument(0))) : nullptr;
				return load && load->operation.starts_with("cbufferLoadLegacy") ? load : nullptr;
			}

			std::string write_constant(const instruction& entry, const instruction& load)
			{
				const auto* handle = this->material.function->find(std::string(load.argument(1)));
				const auto range = handle ? parse_index(handle->argument(2)) : std::nullopt;
				const auto row = parse_index(load.argument(2));
				const auto component = parse_index(entry.argument(1));
				if (!range || !row || !component)
				{
					unsupported("indexed scene constant");
				}

				const auto& binding = this->ranges.at({static_cast<int>(dxil::resource_class_cbv), static_cast<int>(*range)});
				if (binding.lower_bound == 3 && *row == 284)
				{
					return std::format("  {} = add i32 0, 0\n", material_name(entry.result)); // T10 has no scene highlight
				}

				const auto [target_row, target_component] = get_target_constant(binding.lower_bound, static_cast<int>(*row), static_cast<int>(*component));
				const auto name = material_name(entry.result);
				this->operations.emplace(load.operation);
				return std::format("  {}.row = {}\n", name, replace_operand(dxil::replace_values(load.body, material_name), std::format("i32 {})", *row), std::format("i32 {})", target_row)))
					+ std::format("  {} = extractvalue {} {}.row, {}\n", name, load.body.substr(load.body.find("%dx.types.CBufRet"), 21), name, target_component);
			}

			std::string write_material_load(const instruction& entry, const material_address& address, const std::string& text) const
			{
				if (address.layered || address.offset < this->material.layout.header_size)
				{
					unsupported("the material reads the buffer header");
				}

				const auto& source = find_entry(this->material.layout, address.offset);
				const auto slot = (source.texture ? this->route.textures : this->route.constants).at(source.slot);
				const auto offset = get_offset(this->route.layout, source.texture, slot) + address.offset - source.offset;
				const auto name = material_name(entry.result);
				return std::format("  {}.address = add i32 %material.base, {}\n  {} = {}\n", name, offset, name,
					replace_operand(text, std::format("i32 {}, i32 undef)", material_name(std::string(entry.argument(2)))), std::format("i32 {}.address, i32 undef)", name)));
			}

			std::string write_instruction(const instruction& entry)
			{
				const auto text = dxil::replace_values(entry.body, material_name);
				if (entry.operation == "alloca" || entry.operation == "load")
				{
					unsupported("indexed temporaries");
				}

				if (entry.operation.starts_with("cbufferLoadLegacy"))
				{
					return {};
				}

				if (const auto* load = this->find_constant_load(entry))
				{
					return this->write_constant(entry, *load);
				}

				if (entry.body.contains("@dx.op."))
				{
					this->operations.emplace(entry.operation);
				}

				if (entry.is_call("createHandle"))
				{
					return this->write_handle(entry);
				}

				if (const auto address = this->addresses.find(&entry); address != this->addresses.end())
				{
					return this->write_material_load(entry, address->second, text);
				}

				return std::format("  {} = {}\n", material_name(entry.result), entry.operation.starts_with("loadInput") ? this->write_input(entry, text) : text);
			}

			std::string write_branch(const std::size_t block) const
			{
				if (block == this->material.code.last_block)
				{
					return "  br label %dsheen\n";
				}

				const auto& branch = this->material.function->blocks[block].instructions.back();
				const auto join = find_dead_join(this->material.code, block);
				return join ? std::format("  br label %m{}\n", this->material.function->blocks[*join].name)
					: std::format("  {}\n", dxil::replace_values(branch.body, material_name));
			}

			std::string write_prologue()
			{
				const auto input = std::ranges::find(this->lighting.inputs, "GPU_PIPELINE_ID0", &dxil::signature_element::name);
				if (input == this->lighting.inputs.end())
				{
					unsupported("the lighting shader has no material offset");
				}

				this->operations.insert({"cbufferLoadLegacy.i32", "bufferLoad.i32"});
				auto text = std::format("  %material.base = call i32 @dx.op.loadInput.i32(i32 4, i32 {}, i32 0, i8 0, i32 undef)\n", input - this->lighting.inputs.begin());
				text += this->write_buffer_handle("%material.scene", dxil::resource_class_cbv, {0, 3});
				if (!this->lighting.surface[surface_type].empty())
				{
					text += this->write_buffer_handle("%material.data", dxil::resource_class_srv, {1, target_buffer});
					text += std::format("  %material.address = add i32 %material.base, {}\n", get_offset(this->route.layout, false, zonetool::t10::MATERIAL_SLOT_LAYER_TYPE) + 12);
					text += "  %material.row = call %dx.types.ResRet.i32 @dx.op.bufferLoad.i32(i32 68, %dx.types.Handle %material.data, i32 %material.address, i32 undef)\n";
					text += "  %material.type = extractvalue %dx.types.ResRet.i32 %material.row, 0\n";
				}

				return text;
			}

			std::string write_sheen() // JUP tints the sheen with the normalized albedo in the lighting code
			{
				const auto& surface = this->material.surface;
				this->operations.emplace("dot3.f32");
				auto text = std::format("  %sheen.luminance = call float @dx.op.dot3.f32(i32 55, float {}, float {}, float {}, float 0x3FCB367A00000000, float 0x3FE6E2EB20000000, float 0x3FB27BB300000000)\n",
					material_name(surface[surface_red]), material_name(surface[surface_green]), material_name(surface[surface_blue]));
				text += "  %sheen.valid = fcmp fast ogt float %sheen.luminance, 0.000000e+00\n"
					"  %sheen.inverse = fdiv fast float 1.000000e+00, %sheen.luminance\n"
					"  %sheen.scale = select i1 %sheen.valid, float %sheen.inverse, float 0.000000e+00\n";
				for (auto i = 0; i < 3; i++)
				{
					text += std::format("  %sheen.normalized{0} = fmul fast float %sheen.scale, {1}\n"
						"  %sheen.half{0} = fmul fast float %sheen.normalized{0}, 5.000000e-01\n"
						"  %sheen.tint{0} = fadd fast float %sheen.half{0}, 5.000000e-01\n"
						"  %sheen.color{0} = fmul fast float %sheen.tint{0}, {2}\n", i, material_name(surface[surface_red + i]), material_name(surface[surface_unknown11]));
				}

				return text;
			}

			std::string write_material()
			{
				const auto& function = *this->material.function;
				std::vector<std::string> blocks;
				for (const auto index : this->material.code.blocks)
				{
					this->label = "m" + function.blocks[index].name;
					auto text = std::format("\n{}:\n", this->label);
					for (const auto& entry : function.blocks[index].instructions)
					{
						if (this->material.code.values.contains(entry.result))
						{
							text += this->write_instruction(entry);
						}
					}

					this->last_labels.emplace("m" + function.blocks[index].name, this->label);
					blocks.emplace_back(text + this->write_branch(index));
				}

				auto text = this->write_prologue() + std::format("  br label %m{}\n", function.blocks[this->material.code.blocks.front()].name);
				for (const auto& block : blocks)
				{
					std::istringstream stream(block);
					for (std::string line; std::getline(stream, line);)
					{
						text += (line.contains(" = phi ") && !line.contains(".loop ]") ? this->write_phi_labels(line) : line) + "\n";
					}
				}

				return text + "\ndsheen:\n" + this->write_sheen() + "  br label %dcont\n\ndcont:\n";
			}

			std::string write_phi_labels(std::string line) const
			{
				for (auto end = line.find(" ]"); end != std::string::npos; end = line.find(" ]", end + 1))
				{
					const auto begin = line.rfind('%', end) + 1;
					const auto last = this->last_labels.find(line.substr(begin, end - begin));
					if (last != this->last_labels.end())
					{
						line.replace(begin, end - begin, last->second);
						end = begin + last->second.size();
					}
				}

				return line;
			}

			std::string write_lighting_instruction(const instruction& entry, const dxil::value_map& surface) const
			{
				const auto replace = [&](const std::string& value)
				{
					const auto replaced = surface.find(value);
					return replaced == surface.end() ? lighting_name(value) : replaced->second;
				};

				if (!this->material.sharpened_probes)
				{
					if (const auto* gloss = dxil::find_probe_gloss_at(this->lighting.probe_glosses, entry))
					{
						return dxil::write_probe_gloss(*gloss, replace);
					}
				}

				if (this->material.specular_occlusion && this->lighting.ambient.entry == &entry)
				{
					const auto unoccluded = dxil::replace_values(entry.body, [&](const std::string& value)
					{
						return value == this->lighting.ambient.value ? std::string(one) : replace(value);
					});
					return std::format("  {} = {}\n", lighting_name(entry.result), unoccluded);
				}

				const auto& decal_masks = this->lighting.decal_masks;
				const auto mask = decal_masks.products.find(entry.result);
				if (this->material.squared_decal_masks && !decal_masks.squared && mask != decal_masks.products.end())
				{
					return std::format("  %k{} = {}\n  {} = fmul fast float %k{}, {}\n", entry.result.substr(1),
						dxil::replace_values(entry.body, replace), lighting_name(entry.result), entry.result.substr(1), replace(mask->second));
				}

				auto text = dxil::replace_values(entry.body, replace);

				for (const auto& input : entry.inputs)
				{
					if (input.block == this->lighting.function->blocks[this->lighting.prelude.last_block].name)
					{
						const auto old_label = std::format("%d{} ]", input.block);
						text.replace(text.find(old_label), old_label.size(), "%dcont ]");
					}
				}

				return entry.result.empty() ? std::format("  {}\n", text) : std::format("  {} = {}\n", lighting_name(entry.result), text);
			}

			std::string get_surface_value(const std::size_t field) const
			{
				switch (field)
				{
				case surface_unknown11:
					return std::string(one);
				case surface_sheen_red:
				case surface_sheen_red + 1:
				case surface_sheen_red + 2:
					return std::format("%sheen.color{}", field - surface_sheen_red);
				case surface_sheen_exponent:
					return "5.000000e+00";
				case surface_layer_luminance:
					return material_name(this->material.surface[surface_luminance]);
				case surface_puddle_edge:
					return "-1.000000e+00";
				case surface_wetness:
					return std::string(zero);
				case surface_type:
					return "%material.type";
				default:
					return material_name(this->material.surface[field]);
				}
			}

			std::string write_lighting(const std::string& material_code) const
			{
				dxil::value_map surface;
				for (std::size_t field = 0; field < surface_field_count; field++)
				{
					if (!this->lighting.surface[field].empty())
					{
						surface.emplace(this->lighting.surface[field], this->get_surface_value(field));
					}
				}

				std::string text;
				const auto& blocks = this->lighting.function->blocks;
				const auto& prelude = this->lighting.prelude;
				const std::unordered_set<std::size_t> prelude_blocks(prelude.blocks.begin(), prelude.blocks.end());
				const auto splice = std::pair(prelude.last_block, this->lighting.position);
				for (std::size_t i = 0; i < blocks.size(); i++)
				{
					text += std::format("{}d{}:\n", i ? "\n" : "", blocks[i].name);
					for (const auto& entry : blocks[i].instructions)
					{
						const auto position = std::pair(i, entry.position);
						const auto before = i == splice.first ? position < splice : prelude_blocks.contains(i);
						const auto terminator = i != splice.first && entry.position + 1 == blocks[i].instructions.size();
						const auto join = before && terminator ? find_dead_join(prelude, i) : std::nullopt;
						text += position == splice ? material_code : std::string{};
						if (join)
						{
							text += std::format("  br label %d{}\n", blocks[*join].name);
						}
						else if (!before || terminator || prelude.values.contains(entry.result)
							|| (entry.operation == "store" && is_prelude_store(*this->lighting.function, prelude, entry)))
						{
							text += this->write_lighting_instruction(entry, before ? dxil::value_map{} : surface);
						}
					}
				}

				return text;
			}
		};

		dxil::value_set find_blended_values(const function_text& function, const std::string& value)
		{
			dxil::value_set values;
			std::vector pending{value};
			while (!pending.empty())
			{
				const auto current = pending.back();
				pending.pop_back();
				if (current.empty() || !values.emplace(current).second)
				{
					continue;
				}

				for (const auto* user : dxil::find_users(function, current))
				{
					if (user->operation == "phi")
					{
						pending.emplace_back(user->result);
					}
				}
			}

			return values;
		}

		ambient_occlusion find_ambient_occlusion(const function_text& function, const std::string& occlusion)
		{
			ambient_occlusion result{};
			const auto blended = find_blended_values(function, occlusion);
			for (const auto& value : blended)
			{
				const auto users = dxil::find_users(function, value);
				if (std::ranges::any_of(users, [](const instruction* user) { return user->operation == "phi"; }))
				{
					continue;
				}

				for (const auto* user : users)
				{
					if (user->is_call("binary.f32") && user->argument(0) == "36" && user->operands.size() == 2)
					{
						if (result.entry)
						{
							unsupported("the lighting shader has two ambient terms");
						}

						result = {user, value};
					}
				}
			}

			return result;
		}

		slot_map assign_slots(const slot_set& source, const slot_set& reserved, const buffer_layout& layout, const bool texture)
		{
			slot_map slots;
			auto entry = layout.entries.begin();
			for (const auto slot : source)
			{
				entry = std::ranges::find_if(entry, layout.entries.end(), [&](const buffer_entry& candidate) { return candidate.texture == texture && !reserved.contains(candidate.slot); });
				if (entry == layout.entries.end())
				{
					unsupported(std::format("the donor has too few {} slots", texture ? "texture" : "constant"));
				}

				slots.emplace(slot, entry->slot);
				++entry;
			}

			return slots;
		}
	}

	buffer_layout make_source_layout(const slot_set& constants, const slot_set& textures)
	{
		buffer_layout layout{{}, 36, 0, 36};
		for (const auto slot : constants)
		{
			layout.entries.emplace_back(layout.size, slot, false);
			layout.size += constant_size;
		}

		for (const auto slot : textures)
		{
			layout.entries.emplace_back(layout.size, slot, true);
			layout.size += texture_size;
		}

		layout.stride = layout.size;
		return layout;
	}

	buffer_layout make_target_layout(const zonetool::t10::MaterialBufferLayout& source)
	{
		using namespace zonetool::t10;
		buffer_layout layout{{}, 40, 0, 40};
		const auto add = [&](const std::span<const unsigned int> mask, const int first, const bool texture)
		{
			for (auto bit = 0; bit < static_cast<int>(mask.size() * 32); bit++)
			{
				if (mask[bit / 32] & (0x80000000u >> (bit % 32)))
				{
					layout.entries.emplace_back(layout.size, static_cast<unsigned char>(first + bit), texture);
					layout.size += texture ? texture_size : constant_size;
				}
			}
		};

		add(source.constantMask, 0, false);
		add(source.textureMask, 0, true);
		const auto base_size = layout.size;
		for (auto layer = 0; layer < MATERIAL_LAYER_COUNT; layer++)
		{
			add({&source.layerConstantMask, 1}, MATERIAL_SLOT_LAYER_CONSTANT + MATERIAL_LAYER_CONSTANT_COUNT * layer, false);
			add({&source.layerTextureMask, 1}, MATERIAL_SLOT_LAYER_TEXTURE + MATERIAL_LAYER_TEXTURE_COUNT * layer, true);
		}

		layout.stride = std::max(1u, (layout.size - base_size) / MATERIAL_LAYER_COUNT);
		return layout;
	}

	slot_route make_slot_route(const material_slots& material, const material_slots& reserved, const buffer_layout& layout)
	{
		auto constants = reserved.constants;
		constants.emplace(static_cast<unsigned char>(zonetool::t10::MATERIAL_SLOT_LAYER_TYPE));
		return {assign_slots(material.constants, constants, layout, false), assign_slots(material.textures, reserved.textures, layout, true), layout};
	}

	material_shader read_material_shader(const std::string_view container, const buffer_layout& layout)
	{
		material_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.layout = layout;
		shader.inputs = shader.function->read_signature("Input");
		find_material_surface(shader);
		shader.specular_occlusion = dxil::find_ambient_term(*shader.function).specular_only;
		shader.sharpened_probes = !dxil::find_probe_glosses(*shader.function).empty();
		shader.squared_decal_masks = dxil::find_decal_mask_term(*shader.function).squared;

		std::vector<std::string> roots;
		std::ranges::copy_if(shader.surface, std::back_inserter(roots), [](const std::string& value) { return value.starts_with('%'); });
		shader.code = dxil::slice_values(*shader.function, roots);
		shader.slots = read_slots(*shader.function, source_buffer, layout, [&](const instruction& entry) { return shader.code.values.contains(entry.result); });
		return shader;
	}

	lighting_shader read_lighting_shader(const std::string_view container, const buffer_layout& layout)
	{
		lighting_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.inputs = shader.function->read_signature("Input");
		find_lighting_surface(shader);
		shader.ambient = find_ambient_occlusion(*shader.function, shader.surface[surface_occlusion]);
		shader.probe_glosses = dxil::find_probe_glosses(*shader.function);
		shader.decal_masks = dxil::find_decal_mask_term(*shader.function);

		std::vector<std::string> roots;
		const std::unordered_set<std::size_t> blocks(shader.prelude.blocks.begin(), shader.prelude.blocks.end());
		const auto is_after = [&](const instruction& entry)
		{
			return !blocks.contains(entry.block) || (entry.block == shader.prelude.last_block && entry.position >= shader.position);
		};
		dxil::for_each_instruction(*shader.function, [&](const instruction& entry)
		{
			if (is_after(entry) && (entry.result.empty() || entry.operation.starts_with("texture") || entry.operation == "atomicBinOp.i32"))
			{
				std::ranges::copy(entry.operands, std::back_inserter(roots));
			}
		});

		const auto resolve = [&](const std::string& value) { return std::ranges::contains(shader.surface, value) ? std::string{} : value; };
		const auto live = dxil::collect_values(*shader.function, roots, resolve);
		shader.slots = read_slots(*shader.function, target_buffer, layout, [&](const instruction& entry)
		{
			return live.contains(entry.result) && (is_after(entry) || shader.prelude.values.contains(entry.result));
		});
		return shader;
	}

	material_slots read_material_slots(const std::string_view container, const buffer_layout& layout)
	{
		return read_slots(*dxil::parse_function(dxil::disassemble(container)), target_buffer, layout, [](const instruction&) { return true; });
	}

	bool is_additive_shader(const std::string_view container, const buffer_layout& layout)
	{
		const auto text = dxil::disassemble(container);
		if (std::ranges::count(dxil::read_bindings(text) | std::views::keys, dxil::resource_class_srv, &dxil::resource_binding::type) != 2) // no lighting input
		{
			return false;
		}

		const auto slots = read_slots(*dxil::parse_function(text), source_buffer, layout, [](const instruction&) { return true; });
		return slots.constants == additive_slots.constants && slots.textures == additive_slots.textures;
	}

	std::string make_additive_source(const slot_route& route)
	{
		return std::format("#define TINT_OFFSET {}\n#define UV_ANIM_OFFSET {}\n#define COLOR_OFFSET {}\n", get_offset(route.layout, false, route.constants.at(4)),
			get_offset(route.layout, false, route.constants.at(8)), get_offset(route.layout, true, route.textures.at(0))) + R"(
cbuffer scene : register(b3)
{
	float4 scene_data[454];
};

SamplerState material_samplers[4] : register(s7);
Texture2D<float4> bindless_textures[270336] : register(t0, space3);
ByteAddressBuffer material_data : register(t38, space1);

struct ps_input
{
	float4 position : SV_Position;
	nointerpolation uint4 pipeline_id : GPU_PIPELINE_ID0;
	float2 texcoords : TEXCOORDS0;
	float3 lmapcoords : LMAPCOORDS0;
	float3 normal : NORMAL0;
	float4 tangent : TANGENT0;
};

uint get_texture_index(uint index)
{
	const uint4 state = asuint(scene_data[453]);
	if (index < state.z)
	{
		return index;
	}

	if (int(state.w) >= 0 || index == 0)
	{
		return 0;
	}

	const uint step = state.w & 0x7FFFFFFF;
	uint sum = 0;
	do
	{
		index ^= sum;
		sum += step;
	} while (sum != index);

	return index;
}

float4 ps_main(ps_input input) : SV_Target0
{
	const uint base = input.pipeline_id.x;
	const float4 tint = asfloat(material_data.Load4(base + TINT_OFFSET));
	const float4 uv_anim = asfloat(material_data.Load4(base + UV_ANIM_OFFSET));
	const uint color_texture = get_texture_index(material_data.Load(base + COLOR_OFFSET));

	const float time = scene_data[450].w;
	float s, c;
	sincos(time * uv_anim.z, s, c);
	const float2 offset = input.texcoords - 0.5;
	const float2 uv = float2(c * offset.x - s * offset.y, c * offset.y + s * offset.x) + 0.5 + uv_anim.xy * time;

	const float4 texel = bindless_textures[NonUniformResourceIndex(color_texture)].Sample(material_samplers[1], uv);
	const float3 color = texel.rgb * texel.a * tint.rgb * scene_data[26].x;
	if (max(color.r, max(color.g, color.b)) <= 0.000061)
	{
		discard;
	}

	return float4(min(color, 32255.0), 0.0);
}
)";
	}

	bool has_lighting_fields(const material_shader& material, const lighting_shader& lighting)
	{
		return std::ranges::all_of(std::initializer_list{surface_thickness, surface_unknown12, surface_unknown16, surface_unknown19}, [&](const surface_field field)
		{
			return lighting.surface[field].empty() || !material.surface[field].empty();
		});
	}

	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const slot_route& route)
	{
		if (!has_lighting_fields(material, lighting))
		{
			unsupported("the lighting shader has more surface fields");
		}

		return dxil::optimize(shader_writer(material, lighting, route).write());
	}
}
