#include <std_include.hpp>

#include "../include.hpp"
#include "material_splice.hpp"

namespace zonetool::iw9::converter::jup::material
{
	namespace
	{
		constexpr std::string_view zero = "0.000000e+00";
		constexpr std::string_view one = "1.000000e+00";
		constexpr auto constant_size = 16u;
		constexpr auto texture_size = 4u;

		using dxil::function_text;
		using dxil::instruction;

		struct buffer_format
		{
			unsigned int header_size;
			int buffer_register;
		};

		constexpr buffer_format source_format{24, 37};
		constexpr buffer_format target_format{36, 39};

		struct buffer_slot
		{
			unsigned char slot;
			unsigned int component;
			bool texture;
		};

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

		buffer_slot find_slot(const buffer_format& format, const buffer_layout& layout, const unsigned int offset)
		{
			const auto textures = format.header_size + constant_size * static_cast<unsigned int>(layout.constants.size());
			if (offset >= format.header_size && offset < textures)
			{
				const auto position = offset - format.header_size;
				return {layout.constants[position / constant_size], position % constant_size, false};
			}

			if (offset >= textures && (offset - textures) / texture_size < layout.textures.size())
			{
				return {layout.textures[(offset - textures) / texture_size], 0, true};
			}

			unsupported(std::format("material offset {}", offset));
		}

		unsigned int get_offset(const buffer_format& format, const buffer_layout& layout, const buffer_slot& slot)
		{
			const auto& slots = slot.texture ? layout.textures : layout.constants;
			const auto index = static_cast<unsigned int>(std::ranges::find(slots, slot.slot) - slots.begin());
			if (index == slots.size())
			{
				unsupported(std::format("the donor has no {} slot {}", slot.texture ? "texture" : "constant", slot.slot));
			}

			return slot.texture ? format.header_size + constant_size * static_cast<unsigned int>(layout.constants.size()) + texture_size * index
				: format.header_size + constant_size * index + slot.component;
		}

		void add_slot(material_slots& slots, const buffer_slot& slot)
		{
			(slot.texture ? slots.textures : slots.constants).emplace(slot.slot);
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

		std::map<const instruction*, unsigned int> find_material_offsets(const function_text& function, const buffer_format& format)
		{
			std::vector<std::string> addresses;
			const auto handles = find_handles(function, 1, format.buffer_register);
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.operation.starts_with("bufferLoad.") && handles.contains(std::string(entry.argument(1))))
				{
					addresses.emplace_back(entry.argument(2));
				}
			});

			std::map<const instruction*, unsigned int> offsets;
			for (const auto& value : dxil::collect_values(function, addresses))
			{
				const auto* entry = function.find(value);
				if (entry->operation != "add" && entry->operation != "or")
				{
					continue;
				}

				const auto* base = function.find(std::string(entry->argument(0)));
				const auto offset = parse_index(entry->argument(1));
				if (base && base->operation.starts_with("loadInput") && offset)
				{
					offsets.emplace(entry, *offset);
				}
			}

			return offsets;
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

		std::vector<std::string> order_surface_values(const std::vector<std::string>& values)
		{
			for (std::size_t metal = 6; metal + 4 <= values.size(); metal++)
			{
				if (values[metal - 1] == zero && !std::ranges::contains(values.begin() + metal - 6, values.begin() + metal - 1, zero))
				{
					std::vector<std::string> ordered(values.rbegin(), values.rend() - static_cast<std::ptrdiff_t>(metal + 4));
					ordered.insert(ordered.end(), values.begin(), values.begin() + static_cast<std::ptrdiff_t>(metal + 4));
					return ordered;
				}
			}

			unsupported("the shader has a different surface order");
		}

		surface_values read_surface(std::vector<std::string> values)
		{
			const auto count = values.size();
			if (count < 18)
			{
				unsupported("the shader has no surface values");
			}

			auto reversed = values[count - 5] != zero;
			if (reversed && values[4] != zero)
			{
				values = order_surface_values(values);
				reversed = false;
			}

			std::size_t used = 0;
			surface_values surface;
			const auto read = [&](const std::size_t field, const std::size_t size)
			{
				used += size;
				const auto first = reversed ? used - size : count - used;
				std::copy_n(values.begin() + static_cast<std::ptrdiff_t>(first), size, surface.begin() + static_cast<std::ptrdiff_t>(field));
			};

			read(surface_red, 3);
			read(surface_metal, 1);
			used++;
			read(surface_gloss, 1);
			read(surface_occlusion, 1);
			used += 3;
			read(surface_emissive_red, 3);
			if (count >= 21)
			{
				read(surface_unknown16, 3);
			}

			read(surface_unknown11, 1);
			read(surface_unknown12, 1);
			if (count >= 24)
			{
				read(surface_unknown19, 3);
			}

			read(surface_luminance, 1);
			return surface;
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
			if (std::ranges::contains(dxil::find_users(function, merge[metal + 6]->result), "fcmp", &instruction::operation))
			{
				surface[surface_unknown22] = values[metal + 6];
			}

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

		std::string find_thickness(const function_text& function, const std::size_t last_block)
		{
			std::string thickness;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.operation != "fmul" && entry.operation != "fdiv")
				{
					return;
				}

				const auto is_value = [&]
				{
					if (entry.operation == "fmul")
					{
						return entry.argument(1) == "0xBFF7154760000000";
					}

					const auto* divisor = function.find(std::string(entry.argument(1)));
					return divisor && divisor->operation.starts_with("binary.") && divisor->argument(0) == "35" && divisor->argument(2) == "0x3F50624DE0000000";
				};

				const std::string value(entry.argument(0));
				const auto* source = function.find(value);
				if (!source || source->block > last_block || !is_value())
				{
					return;
				}

				if (!thickness.empty() && thickness != value)
				{
					unsupported("the shader has more than one thickness value");
				}

				thickness = value;
			});

			return thickness;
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

			shader.prelude = dxil::slice_block(function, merge_block, {roots.begin(), roots.end()});
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (is_before(entry) && shader.prelude.values.contains(entry.result) && entry.operation == "alloca"
					&& std::ranges::any_of(function.users.at(entry.result), [&](const instruction* user) { return is_before(*user); }))
				{
					unsupported("the lighting shader reads indexed temporaries of the donor material");
				}
			});
		}

		void sort_surface(const function_text& function, const std::vector<const instruction*>& merge, surface_values& surface)
		{
			const auto rank = [&](const std::string& value) { return std::ranges::find(merge, function.find(value)) - merge.begin(); };
			std::ranges::sort(surface.begin() + surface_red, surface.begin() + surface_metal + 1, {}, rank);
			surface[surface_luminance] = merge.back()->result;
			for (auto i = 0; i < 3; i++)
			{
				auto& value = surface[surface_emissive_red + i];
				value = find_merge_value(function, merge, value);
			}

			for (const auto field : {surface_emissive_red, surface_unknown16, surface_unknown19})
			{
				if (!surface[field].empty())
				{
					std::ranges::sort(surface.begin() + field, surface.begin() + field + 3, {}, rank);
				}
			}

			std::ranges::sort(surface.begin() + surface_unknown11, surface.begin() + surface_unknown12 + 1, std::greater{}, rank);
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

			auto surface = object ? read_object_surface(function, *object) : read_surface(dxil::read_surface_values(function, mask_block));
			if (object)
			{
				surface[surface_normal_x].clear();
				for (auto& value : surface)
				{
					value = value.empty() ? value : find_merge_value(function, merge, value);
				}
			}
			else
			{
				sort_surface(function, merge, surface);
			}

			surface[surface_normal_x] = merge[0]->result;
			surface[surface_normal_y] = merge[1]->result;
			surface[surface_thickness] = find_thickness(function, mask_block);

			surface[surface_coverage] = dxil::find_coverage(function, mask_block);

			std::set<std::string> found;
			for (const auto& value : surface)
			{
				if (!value.empty() && !found.emplace(value).second)
				{
					unsupported("two surface fields have the same value");
				}
			}

			if (!std::ranges::all_of(merge, [&](const instruction* entry) { return found.contains(entry->result); }))
			{
				unsupported("the lighting shader has an unknown surface value");
			}

			for (const auto& value : found)
			{
				if (value != surface[surface_coverage] && !std::ranges::contains(merge, function.find(value)))
				{
					unsupported("a surface value is not in the surface merge");
				}
			}

			shader.position = merge.back()->position + 1;
			shader.surface = std::move(surface);
			find_lighting_prelude(shader, merge.front()->block);
		}

		void find_material_surface(material_shader& shader)
		{
			const auto& function = *shader.function;
			const auto object = find_object_surface(function);
			const auto mask_block = object ? object->block : dxil::find_decal_mask_block(function);
			const auto values = object ? object->values : dxil::read_surface_values(function, mask_block);
			shader.surface = object ? read_object_surface(function, *object) : read_surface(values);
			const auto world_normal = object ? shader.surface[surface_normal_x] : values[values.size() - 8];
			shader.surface[surface_unknown22] = zero;
			shader.surface[surface_coverage] = dxil::find_coverage(function, mask_block);
			if (shader.surface[surface_coverage].empty())
			{
				shader.surface[surface_coverage] = one;
			}

			shader.surface[surface_thickness] = find_thickness(function, mask_block);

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

			const std::map<std::pair<int, int>, int> registers
			{
				{{1, 37}, 39}, {{1, 49}, 51}, {{1, 50}, 52}, {{1, 51}, 53}, {{1, 52}, 54}, {{2, 69}, 68}, {{2, 77}, 76}, {{2, 78}, 77},
				{{3, 0}, 0}, {{7, 0}, 0},
			};

			const auto entry = registers.find({binding.space, binding.lower_bound});
			if (entry == registers.end())
			{
				unsupported(std::format("resource t{},space{}", binding.lower_bound, binding.space));
			}

			return {binding.space, entry->second};
		}

		int get_target_row(const int buffer, const int row)
		{
			if (buffer == 2)
			{
				return row;
			}

			const std::map<int, int> rows{{4, 4}, {12, 19}, {15, 22}, {93, 110}, {94, 111}, {95, 112}, {223, 254}, {253, 284}, {328, 361}, {360, 398}};
			const auto entry = rows.find(row);
			if (buffer != 3 || entry == rows.end())
			{
				unsupported(std::format("scene constant cb{}[{}]", buffer, row));
			}

			return entry->second;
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
				offsets(find_material_offsets(*material_.function, source_format)), bindings(dxil::read_bindings(lighting_.function->footer))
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
			std::map<const instruction*, unsigned int> offsets;
			std::vector<std::pair<dxil::resource_binding, std::int32_t>> bindings;
			std::map<std::pair<int, int>, dxil::resource_binding> ranges;
			std::set<std::string> operations;

			static std::string material_name(const std::string& value)
			{
				return value.starts_with('%') ? "%m" + value.substr(1) : value;
			}

			static std::string lighting_name(const std::string& value)
			{
				return "%d" + value.substr(1);
			}

			std::string write_handle(const instruction& entry) const
			{
				const auto type = parse_index(entry.argument(1));
				const auto range = parse_index(entry.argument(2));
				const auto& source = this->ranges.at({static_cast<int>(type.value()), static_cast<int>(range.value())});
				const auto target = get_target_binding(source);
				const auto bound = std::ranges::find_if(this->bindings, [&](const auto& binding)
				{
					return binding.first.type == source.type && binding.first.kind == source.kind && binding.first.space == target.space
						&& binding.first.lower_bound == target.lower_bound;
				});

				if (bound == this->bindings.end())
				{
					unsupported(std::format("the lighting shader has no resource {}:{},space{}", static_cast<int>(source.type), target.lower_bound, target.space));
				}

				const auto index = parse_index(entry.argument(3));
				const auto address = index ? std::to_string(*index - source.lower_bound + target.lower_bound) : material_name(std::string(entry.argument(3)));
				return std::format("call %dx.types.Handle @dx.op.createHandle(i32 57, i8 {}, i32 {}, i32 {}, i1 {})", *type, bound->second, address, entry.argument(4));
			}

			std::string write_input(const instruction& entry, const std::string& text) const
			{
				const auto& input = this->material.inputs.at(parse_index(entry.argument(1)).value());
				auto name = input.name;
				auto component = parse_index(entry.argument(3)).value();
				if (name == "MATERIAL_DATA_OFFSET0" || name == "PACKED_TRI_DATA0")
				{
					if (component != 0 && (component != 2 || name != "PACKED_TRI_DATA0"))
					{
						unsupported(std::format("input {}.{}", name, component));
					}

					name = "GPU_PIPELINE_ID0";
					component = component == 2 ? 3 : 0;
				}

				const auto target = std::ranges::find(this->lighting.inputs, name, &dxil::signature_element::name);
				if (target == this->lighting.inputs.end() || !target->mask.contains("xyzw"[component]))
				{
					unsupported(std::format("the lighting shader has no input {}.{}", name, component));
				}

				const auto type = text.substr(0, text.find('('));
				return std::format("{}(i32 4, i32 {}, i32 0, i8 {}, i32 undef)", type, target - this->lighting.inputs.begin(), component);
			}

			std::string write_constant(const instruction& entry, const std::string& text) const
			{
				const auto* handle = this->material.function->find(std::string(entry.argument(1)));
				const auto range = handle ? parse_index(handle->argument(2)) : std::nullopt;
				const auto row = parse_index(entry.argument(2));
				if (!range || !row)
				{
					unsupported("indexed scene constant");
				}

				const auto& binding = this->ranges.at({static_cast<int>(dxil::resource_class_cbv), static_cast<int>(*range)});
				const auto target = get_target_row(binding.lower_bound, static_cast<int>(*row));
				return replace_operand(text, std::format("i32 {})", *row), std::format("i32 {})", target));
			}

			bool is_probe_fade(const instruction& entry) const
			{
				const auto* load = entry.operation == "extractvalue" ? this->material.function->find(std::string(entry.argument(0))) : nullptr;
				return load && load->operation.starts_with("cbufferLoadLegacy") && load->argument(2) == "328";
			}

			std::string write_transient_index(const instruction& entry)
			{
				const auto bound = std::ranges::find_if(this->bindings, [](const auto& binding)
				{
					return binding.first.type == dxil::resource_class_srv && binding.first.space == 1 && binding.first.lower_bound == 45;
				});

				const auto input = std::ranges::find(this->lighting.inputs, "GPU_PIPELINE_ID0", &dxil::signature_element::name);
				if (bound == this->bindings.end() || input == this->lighting.inputs.end())
				{
					unsupported("the lighting shader has no transient index");
				}

				this->operations.emplace("bufferLoad.i32");
				const auto name = material_name(entry.result);
				return std::format("  {0}.handle = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 0, i32 {1}, i32 45, i1 false)\n"
					"  {0}.pipeline = call i32 @dx.op.loadInput.i32(i32 4, i32 {2}, i32 0, i8 3, i32 undef)\n"
					"  {0}.record = shl i32 {0}.pipeline, 7\n"
					"  {0}.address = or i32 {0}.record, 16\n"
					"  {0}.data = call %dx.types.ResRet.i32 @dx.op.bufferLoad.i32(i32 68, %dx.types.Handle {0}.handle, i32 {0}.address, i32 undef)\n"
					"  {0} = extractvalue %dx.types.ResRet.i32 {0}.data, 0\n", name, bound->second, input - this->lighting.inputs.begin());
			}

			std::string write_offset(const instruction& entry, const unsigned int offset) const
			{
				auto slot = find_slot(source_format, this->material.layout, offset);
				slot.slot = (slot.texture ? this->route.textures : this->route.constants).at(slot.slot);
				return std::format("add i32 {}, {}", material_name(std::string(entry.argument(0))), get_offset(target_format, this->route.layout, slot));
			}

			std::string write_instruction(const instruction& entry)
			{
				auto text = dxil::replace_values(entry.body, material_name);
				if (entry.operation == "alloca" || entry.operation == "load")
				{
					unsupported("indexed temporaries");
				}

				if (entry.body.contains("@dx.op."))
				{
					this->operations.emplace(entry.operation);
				}

				if (entry.operation.starts_with("loadInput") && this->material.inputs.at(parse_index(entry.argument(1)).value()).name == "TRANSIENT_INDEX0")
				{
					return this->write_transient_index(entry);
				}

				if (entry.is_call("createHandle"))
				{
					text = this->write_handle(entry);
				}
				else if (entry.operation.starts_with("loadInput"))
				{
					text = this->write_input(entry, text);
				}
				else if (entry.operation.starts_with("cbufferLoadLegacy"))
				{
					text = this->write_constant(entry, text);
				}
				else if (this->is_probe_fade(entry))
				{
					text = text.substr(0, text.rfind(',')) + ", 3";
				}
				else if (const auto offset = this->offsets.find(&entry); offset != this->offsets.end())
				{
					text = this->write_offset(entry, offset->second);
				}

				return std::format("  {} = {}\n", material_name(entry.result), text);
			}

			std::string write_branch(const std::size_t block) const
			{
				if (block == this->material.code.last_block)
				{
					return "  br label %dcont\n";
				}

				const auto& branch = this->material.function->blocks[block].instructions.back();
				const auto join = find_dead_join(this->material.code, block);
				return join ? std::format("  br label %m{}\n", this->material.function->blocks[*join].name)
					: std::format("  {}\n", dxil::replace_values(branch.body, material_name));
			}

			std::string write_material()
			{
				const auto& function = *this->material.function;
				auto text = std::format("  br label %m{}\n", function.blocks[this->material.code.blocks.front()].name);
				for (const auto index : this->material.code.blocks)
				{
					text += std::format("\nm{}:\n", function.blocks[index].name);
					for (const auto& entry : function.blocks[index].instructions)
					{
						if (this->material.code.values.contains(entry.result))
						{
							text += this->write_instruction(entry);
						}
					}

					text += this->write_branch(index);
				}

				return text + "\ndcont:\n";
			}

			std::string write_lighting_instruction(const instruction& entry, const dxil::value_map& surface) const
			{
				const auto replace = [&](const std::string& value)
				{
					const auto replaced = surface.find(value);
					return replaced == surface.end() ? lighting_name(value) : replaced->second;
				};

				const auto& ambient = this->lighting.ambient;
				if (this->material.specular_occlusion && (ambient.diffuse.contains(entry.result) || ambient.unoccluded.contains(entry.result)))
				{
					return dxil::write_ambient_instruction(ambient, entry, replace);
				}

				if (!this->material.sharpened_probes && this->lighting.probe_gloss && this->lighting.probe_gloss->sharpened == &entry)
				{
					return dxil::write_probe_gloss(*this->lighting.probe_gloss, replace);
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
						const auto label = std::format("%d{} ]", input.block);
						text.replace(text.find(label), label.size(), "%dcont ]");
					}
				}

				return entry.result.empty() ? std::format("  {}\n", text) : std::format("  {} = {}\n", lighting_name(entry.result), text);
			}

			std::string write_lighting(const std::string& material_code) const
			{
				dxil::value_map surface;
				for (std::size_t field = 0; field < surface_field_count; field++)
				{
					if (!this->lighting.surface[field].empty())
					{
						surface.emplace(this->lighting.surface[field], material_name(this->material.surface[field]));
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
						else if (!before || terminator || prelude.values.contains(entry.result))
						{
							text += this->write_lighting_instruction(entry, before ? dxil::value_map{} : surface);
						}
					}
				}

				return text;
			}
		};

		slot_map assign_slots(const slot_set& source, const slot_set& lighting, const slot_set& others, std::vector<unsigned char>& donor, const bool can_append)
		{
			slot_map slots;
			slot_set used(lighting);
			for (const auto slot : source)
			{
				if (std::ranges::contains(donor, slot) && used.emplace(slot).second)
				{
					slots.emplace(slot, slot);
				}
			}

			used.insert(others.begin(), others.end());
			for (const auto slot : source)
			{
				if (slots.contains(slot))
				{
					continue;
				}

				auto free = std::ranges::find_if(donor, [&](const unsigned char candidate) { return !used.contains(candidate); });
				if (free == donor.end())
				{
					if (!can_append || donor.empty() || donor.back() >= 127)
					{
						unsupported(std::format("the donor has no free slot for {}", slot));
					}

					donor.emplace_back(donor.back() + 1);
					free = std::prev(donor.end());
				}

				used.emplace(*free);
				slots.emplace(slot, *free);
			}

			return slots;
		}

		material_slots read_slots(const function_text& function, const buffer_format& format, const buffer_layout& layout,
			const std::function<bool(const instruction&)>& is_used)
		{
			material_slots slots;
			for (const auto& [entry, offset] : find_material_offsets(function, format))
			{
				if (is_used(*entry))
				{
					add_slot(slots, find_slot(format, layout, offset));
				}
			}

			return slots;
		}
	}

	slot_route make_slot_route(const material_slots& material, const material_slots& lighting, const material_slots& other, const buffer_layout& layout)
	{
		slot_route route{{}, {}, layout};
		route.constants = assign_slots(material.constants, lighting.constants, other.constants, route.layout.constants, false);
		route.textures = assign_slots(material.textures, lighting.textures, other.textures, route.layout.textures, true);
		return route;
	}

	material_shader read_material_shader(const std::string_view container, const buffer_layout& layout)
	{
		material_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.layout = layout;
		shader.inputs = shader.function->read_signature("Input");
		find_material_surface(shader);
		shader.specular_occlusion = dxil::find_ambient_term(*shader.function).specular_only;
		shader.sharpened_probes = dxil::find_probe_gloss(*shader.function).has_value();
		shader.squared_decal_masks = dxil::find_decal_mask_term(*shader.function).squared;

		std::vector<std::string> roots;
		std::ranges::copy_if(shader.surface, std::back_inserter(roots), [](const std::string& value) { return value.starts_with('%'); });
		shader.code = dxil::slice_values(*shader.function, roots);
		shader.slots = read_slots(*shader.function, source_format, layout, [&](const instruction& entry) { return shader.code.values.contains(entry.result); });
		return shader;
	}

	lighting_shader read_lighting_shader(const std::string_view container, const buffer_layout& layout)
	{
		lighting_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.inputs = shader.function->read_signature("Input");
		find_lighting_surface(shader);
		shader.ambient = dxil::find_ambient_term(*shader.function);
		shader.probe_gloss = dxil::find_probe_gloss(*shader.function);
		shader.decal_masks = dxil::find_decal_mask_term(*shader.function);
		const std::unordered_set<std::size_t> blocks(shader.prelude.blocks.begin(), shader.prelude.blocks.end());
		shader.slots = read_slots(*shader.function, target_format, layout, [&](const instruction& entry)
		{
			return !blocks.contains(entry.block) || shader.prelude.values.contains(entry.result)
				|| (entry.block == shader.prelude.last_block && entry.position >= shader.position);
		});
		return shader;
	}

	material_slots read_material_slots(const std::string_view container, const buffer_layout& layout)
	{
		return read_slots(*dxil::parse_function(dxil::disassemble(container)), target_format, layout, [](const instruction&) { return true; });
	}

	bool has_same_fields(const material_shader& material, const lighting_shader& lighting)
	{
		return std::ranges::all_of(std::initializer_list{surface_thickness, surface_unknown16, surface_unknown19}, [&](const surface_field field)
		{
			return material.surface[field].empty() == lighting.surface[field].empty();
		});
	}

	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const slot_route& route)
	{
		if (!has_same_fields(material, lighting))
		{
			unsupported("the lighting shader has different surface fields");
		}

		return dxil::optimize(shader_writer(material, lighting, route).write());
	}
}
