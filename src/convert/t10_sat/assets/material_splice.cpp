#include <std_include.hpp>

#include "material_splice.hpp"

namespace zonetool::t10::converter::sat::native_shaders
{
	namespace
	{
		constexpr std::string_view zero = "0.000000e+00";
		constexpr std::string_view one = "1.000000e+00";
		constexpr auto constant_size = 16u;
		constexpr auto texture_size = 4u;
		constexpr auto buffer_header_size = 40u;

		using dxil::function_text;
		using dxil::instruction;
		using address_map = std::map<const instruction*, buffer_address>;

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

		bool add_address_term(const function_text& function, const std::string& value, buffer_address& address)
		{
			if (const auto offset = parse_index(value))
			{
				address.offset += *offset;
				return true;
			}

			const auto* entry = function.find(value);
			const auto* load = entry && entry->operation == "extractvalue" ? function.find(std::string(entry->argument(0))) : nullptr;
			if (load && load->operation.starts_with("bufferLoad."))
			{
				return true;
			}

			if (entry && entry->operation == "add")
			{
				return add_address_term(function, std::string(entry->argument(0)), address) && add_address_term(function, std::string(entry->argument(1)), address);
			}

			if (entry && entry->operation == "mul" && address.layer.empty())
			{
				address.layer = entry->argument(0);
				return true;
			}

			return entry && entry->operation.starts_with("loadInput");
		}

		address_map find_addresses(const function_text& function, const shader_game game)
		{
			address_map addresses;
			const auto handles = find_handles(function, 1, game == shader_game::t10 ? 38 : 42);
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (!entry.operation.starts_with("bufferLoad.") || !handles.contains(std::string(entry.argument(1))))
				{
					return;
				}

				buffer_address address{};
				address.known = add_address_term(function, std::string(entry.argument(2)), address);
				addresses.emplace(&entry, address);
			});

			return addresses;
		}

		buffer_slots read_slots(const function_text& function, const shader_game game, const buffer_layout& layout, const std::function<bool(const instruction&)>& is_used)
		{
			buffer_slots slots;
			for (const auto& [entry, address] : find_addresses(function, game))
			{
				if (!is_used(*entry) || (address.known && address.offset < buffer_header_size))
				{
					continue;
				}

				if (!address.known)
				{
					unsupported("the shader has a different material address");
				}

				const auto& bound = find_entry(layout, address.offset);
				if (address.layer.empty())
				{
					(bound.texture ? slots.textures : slots.constants).emplace(bound.slot);
					continue;
				}

				(bound.texture ? slots.layer_textures : slots.layer_constants).emplace(bound.slot);
				for (auto layer = 0u; layer < layout.layer_count; layer++)
				{
					const auto& copy = find_entry(layout, bound.offset + layer * layout.stride);
					(copy.texture ? slots.textures : slots.constants).emplace(copy.slot);
				}
			}

			return slots;
		}

		std::string describe_use(const instruction& user, const std::string& value)
		{
			auto text = user.operation + "(";
			for (const auto& argument : user.arguments)
			{
				text += argument == value ? "X," : argument.starts_with('%') ? "_," : argument + ",";
			}

			return text;
		}

		class surface_uses
		{
		public:
			surface_uses(const function_text& function, const std::string& value, const std::function<bool(const instruction&)>& is_after)
			{
				dxil::value_set visited;
				std::vector pending{value};
				while (!pending.empty())
				{
					const auto current = pending.back();
					pending.pop_back();
					const auto users = function.users.find(current);
					if (!visited.emplace(current).second || users == function.users.end())
					{
						continue;
					}

					for (const auto* user : users->second)
					{
						if (!is_after(*user))
						{
							continue;
						}

						if (user->operation == "phi")
						{
							pending.emplace_back(user->result);
							const auto position = std::pair(user->block, user->position);
							this->phi = this->phi ? std::min(*this->phi, position) : position;
						}
						else
						{
							this->texts.emplace(describe_use(*user, current));
							this->total++;
						}
					}
				}
			}

			bool has(const std::string_view text) const
			{
				return std::ranges::any_of(this->texts, [&](const std::string& use) { return use.contains(text); });
			}

			bool starts(const std::string_view text) const
			{
				return std::ranges::any_of(this->texts, [&](const std::string& use) { return use.starts_with(text); });
			}

			std::size_t count() const
			{
				return this->total;
			}

			bool is_used() const
			{
				return this->phi || !this->texts.empty();
			}

			const std::optional<std::pair<std::size_t, std::size_t>>& first_phi() const
			{
				return this->phi;
			}

		private:
			std::set<std::string> texts;
			std::size_t total{};
			std::optional<std::pair<std::size_t, std::size_t>> phi;
		};

		std::optional<surface_field> find_color_field(const surface_uses& uses)
		{
			if (uses.starts("unary.f32(23,X"))
			{
				return surface_absorption_red;
			}

			if (uses.starts("select(_,0.000000e+00,X"))
			{
				return surface_unknown17;
			}

			if (uses.starts("fadd(X,_"))
			{
				return surface_red;
			}

			if (uses.starts("dot3.f32(55,X,_,_,0x3FCB367A00000000"))
			{
				return surface_subsurface_red;
			}

			if (uses.starts("fadd(_,X") && uses.starts("fsub(_,X") && !uses.starts("fsub(X,_"))
			{
				return surface_emissive_red;
			}

			return uses.starts("fmul(_,X") && !uses.starts("fadd(_,X") ? std::optional(surface_sheen_red) : std::nullopt;
		}

		std::optional<surface_field> find_scalar_field(const surface_uses& uses)
		{
			if (uses.has("0xBFB99999A0000000"))
			{
				return surface_metal;
			}

			if (uses.starts("unary.f32(7,X"))
			{
				return uses.has("0x3F70101020000000") ? surface_wetness : surface_gloss;
			}

			if (uses.starts("binary.f32(35,-1.000000e+00,X"))
			{
				return surface_puddle_edge;
			}

			if (uses.starts("binary.f32(35,X,_"))
			{
				return surface_coverage;
			}

			if (uses.has("0xBFF7154760000000"))
			{
				return surface_subsurface_distance;
			}

			if (uses.starts("sampleLevel"))
			{
				return surface_thickness;
			}

			if (uses.has("0x41EFBF8940000000"))
			{
				return surface_sheen_exponent;
			}

			if (uses.starts("fcmp(X,1.000000e+00"))
			{
				return surface_unknown33;
			}

			if (uses.starts("binary.f32(36,X") || uses.starts("fcmp(X,_") || uses.starts("fadd(X,-1.000000e+00"))
			{
				return surface_occlusion;
			}

			if (uses.starts("fcmp(X,0.000000e+00"))
			{
				return uses.starts("fmul(X,5.000000e-01") ? surface_unknown34 : surface_unknown29;
			}

			const auto scales = uses.starts("fmul(_,X");
			const auto inverts = uses.starts("fsub(1.000000e+00,X");
			if (scales && inverts)
			{
				return uses.starts("fsub(X,_") ? surface_sheen_exponent : surface_luminance;
			}

			if (inverts)
			{
				return surface_occlusion;
			}

			return scales && uses.starts("fsub(X,_") ? std::optional(uses.starts("fadd(_,X") ? surface_unknown28 : surface_sheen_scale) : std::nullopt;
		}

		void set_field(surface_values& surface, const std::optional<surface_field> field, const std::string& value)
		{
			if (!field)
			{
				unsupported("the shader has an unknown surface value");
			}

			if (!surface[*field].empty())
			{
				unsupported(std::format("two surface values have the use of field {}", static_cast<int>(*field)));
			}

			surface[*field] = value;
		}

		bool is_metal_color(const function_text& function, const std::string& value, const std::size_t block) // specular color of a metal
		{
			dxil::value_set visited;
			std::vector pending{value};
			while (!pending.empty())
			{
				const auto current = pending.back();
				pending.pop_back();
				if (!visited.emplace(current).second)
				{
					continue;
				}

				for (const auto* user : dxil::find_users(function, current))
				{
					if (user->block < block)
					{
						continue;
					}

					if (user->operation == "phi")
					{
						pending.emplace_back(user->result);
						continue;
					}

					const auto* factor = user->operation == "fmul" ? function.find(std::string(user->argument(0))) : nullptr;
					if (factor && factor->operation == "fmul" && factor->argument(1) == "0x3FF1C71C80000000")
					{
						return true;
					}
				}
			}

			return false;
		}

		std::size_t find_metal(const function_text& function, const std::vector<const instruction*>& merge)
		{
			const auto block = merge.front()->block;
			return static_cast<std::size_t>(std::ranges::find_if(merge, [&](const instruction* entry)
			{
				return surface_uses(function, entry->result, [&](const instruction& user) { return user.block >= block; }).has("0xBFB99999A0000000");
			}) - merge.begin());
		}

		bool is_reachable(const function_text& function, const std::size_t from, const std::size_t to)
		{
			std::vector<bool> visited(function.blocks.size());
			std::vector pending{from};
			while (!pending.empty())
			{
				const auto block = pending.back();
				pending.pop_back();
				for (const auto next : function.blocks[block].successors)
				{
					if (next == to)
					{
						return true;
					}

					if (!visited[next])
					{
						visited[next] = true;
						pending.emplace_back(next);
					}
				}
			}

			return false;
		}

		bool is_forwarded(const function_text& function, const std::vector<const instruction*>& merge) // a later merge selects these values
		{
			return std::ranges::all_of(merge, [&](const instruction* entry)
			{
				const auto users = function.users.find(entry->result);
				return users == function.users.end() || std::ranges::all_of(users->second, [](const instruction* user) { return user->operation == "phi"; });
			});
		}

		std::vector<const instruction*> find_block_merge(const function_text& function, const dxil::basic_block& block)
		{
			constexpr auto minimum_values = 11;
			std::vector<const instruction*> merge;
			for (const auto& entry : block.instructions)
			{
				if (entry.body.starts_with("phi float "))
				{
					merge.emplace_back(&entry);
				}
			}

			return merge.size() >= minimum_values && !is_forwarded(function, merge) && find_metal(function, merge) < merge.size() ? merge : std::vector<const instruction*>{};
		}

		std::vector<const instruction*> find_base_merge(const function_text& function, const std::vector<const instruction*>& coat) // surface below a coat with its own layers
		{
			const auto coat_values = dxil::collect_values(function, {coat[find_metal(function, coat)]->result});
			for (std::size_t i = 0; i < coat.front()->block; i++)
			{
				const auto merge = find_block_merge(function, function.blocks[i]);
				if (!merge.empty() && !is_reachable(function, i, i))
				{
					return coat_values.contains(merge[find_metal(function, merge)]->result) ? std::vector<const instruction*>{} : merge;
				}
			}

			return {};
		}

		std::optional<std::vector<const instruction*>> find_merge(const function_text& function, const shader_game game, bool& coat)
		{
			std::size_t last_layer_block{};
			for (const auto& [entry, address] : find_addresses(function, game))
			{
				last_layer_block = address.known && address.layer.empty() ? last_layer_block : std::max(last_layer_block, entry->block);
			}

			for (const auto& block : function.blocks | std::views::drop(last_layer_block))
			{
				const auto merge = find_block_merge(function, block);
				if (merge.empty() || is_reachable(function, merge.front()->block, last_layer_block))
				{
					continue;
				}

				const auto base = find_base_merge(function, merge);
				coat = !base.empty();
				return coat ? base : merge;
			}

			return {};
		}

		void find_merge_integers(const function_text& function, const std::size_t block, surface_values& surface)
		{
			for (const auto& entry : function.blocks[block].instructions)
			{
				if (!entry.body.starts_with("phi i32 "))
				{
					continue;
				}

				const surface_uses uses(function, entry.result, [&](const instruction& user) { return user.block >= block; });
				const auto is_type = uses.starts("shl(X,6") || uses.starts("mul(X,60") || uses.starts("icmp(X,7") || uses.starts("icmp(X,8");
				if (!is_type && !uses.starts("bitcast("))
				{
					unsupported("the shader has an unknown surface index");
				}

				set_field(surface, is_type ? surface_type : surface_unknown38, entry.result);
			}
		}

		std::vector<std::string> find_known_operands(const instruction& entry, const std::size_t first, const std::size_t count, const std::function<bool(const std::string&)>& is_known)
		{
			std::vector<std::string> result;
			for (auto i = first; i < first + count; i++)
			{
				if (std::string value(entry.argument(i)); is_known(value))
				{
					result.emplace_back(std::move(value));
				}
			}

			return result.size() == count ? result : std::vector<std::string>{};
		}

		dxil::value_set find_view_vector(const function_text& function, const instruction& facing)
		{
			std::vector<std::string> view;
			for (auto i = 4; i < 7; i++)
			{
				const auto* negated = function.find(std::string(facing.argument(i)));
				const auto* normalized = negated && negated->operation == "fsub" ? function.find(std::string(negated->argument(1))) : nullptr;
				if (!normalized || normalized->operation != "fmul")
				{
					unsupported("the lighting has an unknown view vector");
				}

				view.emplace_back(normalized->argument(1));
			}

			return dxil::collect_values(function, view, {});
		}

		dxil::value_set find_unknown_values(const function_text& function, const shader_game game, const surface_values& surface, const dxil::value_set& view,
			const std::function<bool(const instruction&)>& is_before)
		{
			dxil::value_set loads;
			for (const auto* entry : find_addresses(function, game) | std::views::keys)
			{
				loads.emplace(entry->result);
			}

			const auto resolve = [&](const std::string& value) { return view.contains(value) || std::ranges::contains(surface, value) ? std::string{} : value; };
			dxil::value_set unknown;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				for (const auto& operand : is_before(entry) ? std::vector<std::string>{} : entry.operands)
				{
					const auto* value = function.find(operand);
					if (value && is_before(*value) && !unknown.contains(operand)
						&& std::ranges::any_of(dxil::collect_values(function, {operand}, resolve), [&](const std::string& name) { return loads.contains(name); }))
					{
						unknown.emplace(operand);
					}
				}
			});

			return unknown;
		}

		void find_transmission(const function_text& function, dxil::value_set& unknown, surface_values& surface)
		{
			for (const auto& block : function.blocks)
			{
				for (const auto& group : block.instructions | std::views::slide(3))
				{
					if (std::ranges::all_of(group, [&](const instruction& entry) { return entry.operation == "fmul" && unknown.contains(std::string(entry.argument(1))); }))
					{
						for (auto component = 0; component < 3; component++)
						{
							surface[surface_transmission_red + component] = group[component].argument(1);
							unknown.erase(surface[surface_transmission_red + component]);
						}

						return;
					}
				}
			}
		}

		std::pair<std::size_t, std::size_t> find_plain_surface(const function_text& function, const shader_game game, surface_values& surface) // no layer or puddle branch
		{
			std::vector<const instruction*> metals;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.operation == "fadd" && entry.argument(1) == "0xBFB99999A0000000")
				{
					metals.emplace_back(&entry);
				}
			});

			if (metals.size() != 1)
			{
				unsupported("the shader has no surface merge");
			}

			const auto splice = std::pair(metals.front()->block, metals.front()->position);
			const auto is_before = [&](const instruction& entry) { return std::pair(entry.block, entry.position) < splice; };
			const auto is_known = [&](const std::string& value)
			{
				const auto* entry = function.find(value);
				return entry && is_before(*entry);
			};

			surface[surface_metal] = metals.front()->argument(0);
			const instruction* facing{};
			auto color = static_cast<std::size_t>(surface_red);
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (is_before(entry))
				{
					return;
				}

				if (const auto value = entry.operation == "fmul" ? find_known_operands(entry, 1, 1, is_known) : std::vector<std::string>{}; !value.empty() && color < surface_red + 3)
				{
					surface[color++] = value.front();
				}

				if (const auto normal = entry.is_call("dot3.f32") ? find_known_operands(entry, 1, 3, is_known) : std::vector<std::string>{};
					!facing && !normal.empty() && find_known_operands(entry, 4, 3, is_known).empty())
				{
					facing = &entry;
					std::ranges::copy(normal, surface.begin() + surface_world_normal_x);
				}
			});

			if (!facing || color != surface_red + 3)
			{
				unsupported("the shader has no surface merge");
			}

			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				for (const auto& operand : entry.operands)
				{
					if (is_before(entry) || !is_known(operand) || std::ranges::contains(surface, operand))
					{
						continue;
					}

					const surface_uses uses(function, operand, [&](const instruction& user) { return !is_before(user); });
					if (uses.starts("fmul(X,9.843750e-01"))
					{
						set_field(surface, surface_gloss, operand);
					}
					else if (uses.starts("binary.f32(36,1.000000e+00,X") || uses.starts("fadd(X,-1.000000e+00")
						|| (uses.starts("fsub(1.000000e+00,X") && !uses.starts("fmul(_,X")))
					{
						set_field(surface, surface_occlusion, operand);
					}
				}
			});

			auto unknown = find_unknown_values(function, game, surface, find_view_vector(function, *facing), is_before);
			find_transmission(function, unknown, surface);
			if (!unknown.empty())
			{
				unsupported("the shader has an unknown surface value");
			}

			return splice;
		}

		std::size_t find_merge_surface(const function_text& function, const shader_game game, const std::vector<const instruction*>& merge, surface_values& surface)
		{
			const auto block = merge.front()->block;
			const auto metal = find_metal(function, merge);
			const auto get_uses = [&](const std::size_t index)
			{
				return surface_uses(function, merge[index]->result, [&](const instruction& user) { return user.block >= block; });
			};

			if (metal % 3 != 2 || !get_uses(0).starts("dot2.f32(54,X,_,X,_"))
			{
				unsupported("the shader has an unknown surface order");
			}

			surface[surface_normal_x] = merge[0]->result;
			surface[surface_normal_y] = merge[1]->result;
			std::vector<std::size_t> unknown;
			const auto set_color = [&](const std::size_t first, const surface_field field)
			{
				for (auto component = 0; component < 3; component++)
				{
					set_field(surface, static_cast<surface_field>(field + component), merge[first + component]->result);
				}
			};

			std::vector<std::pair<std::size_t, std::size_t>> sheens;
			for (std::size_t i = 2; i < metal; i += 3)
			{
				const auto uses = get_uses(i);
				const auto field = is_metal_color(function, merge[i]->result, block) ? std::optional(surface_red) : find_color_field(uses);
				if (field == surface_sheen_red)
				{
					sheens.emplace_back(uses.count(), i);
				}
				else if (field)
				{
					set_color(i, *field);
				}
				else
				{
					unknown.emplace_back(i);
				}
			}

			std::ranges::sort(sheens, std::greater{});
			for (std::size_t i = 0; i < sheens.size(); i++)
			{
				set_color(sheens[i].second, i ? surface_unknown35 : surface_sheen_red);
			}

			for (const auto first : unknown)
			{
				set_color(first, surface[surface_red].empty() ? surface_red : surface_sheen_red);
			}

			for (auto i = metal; i < merge.size(); i++)
			{
				auto field = find_scalar_field(get_uses(i));
				if (game == shader_game::t10 && field == surface_sheen_scale)
				{
					field = surface_unknown28;
				}

				if (!field && i == metal + 1)
				{
					field = surface_coverage;
				}

				if (merge[i - 1]->result == surface[surface_gloss])
				{
					field = surface_occlusion;
				}

				set_field(surface, field, merge[i]->result);
			}

			find_merge_integers(function, block, surface);
			return block;
		}

		std::optional<std::size_t> find_chained_block(const function_text& function)
		{
			const auto block = std::ranges::find(function.blocks, "dsheen", &dxil::basic_block::name);
			return block == function.blocks.end() ? std::nullopt : std::optional(static_cast<std::size_t>(block - function.blocks.begin()));
		}

		bool is_thermal_level(const surface_uses& uses)
		{
			return uses.starts("binary.f32(35,X,_") && uses.starts("fadd(_,X") && !uses.has("fmul(") && !uses.has("fsub(");
		}

		void find_chained_surface(const function_text& function, const std::size_t block, surface_values& surface)
		{
			using color_channel = std::pair<std::pair<std::size_t, std::size_t>, std::string>;
			std::map<surface_field, std::vector<color_channel>> colors;
			const auto is_material = [&](const instruction& entry)
			{
				return entry.block < block || (entry.block == block && (entry.result.starts_with("%m") || entry.result.starts_with("%sheen.")));
			};

			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				if (!is_material(entry) || (!entry.result.starts_with("%m") && !entry.result.starts_with("%sheen.color")))
				{
					return;
				}

				const surface_uses uses(function, entry.result, [&](const instruction& user) { return !is_material(user); });
				if (!uses.is_used() || is_thermal_level(uses))
				{
					return;
				}

				if (entry.result.starts_with("%sheen.color"))
				{
					set_field(surface, static_cast<surface_field>(surface_sheen_red + entry.result.back() - '0'), entry.result);
					return;
				}

				if (uses.starts("shl(X,6"))
				{
					set_field(surface, surface_type, entry.result);
					return;
				}

				if (uses.starts("dot2.f32(54,X,_,X,_") || uses.starts("dot2.f32(54,_,X,_,X"))
				{
					set_field(surface, uses.starts("dot2.f32(54,X") ? surface_normal_x : surface_normal_y, entry.result);
					return;
				}

				const auto is_tinted = uses.starts("fadd(_,X") && uses.starts("fsub(_,X") && !uses.starts("fsub(1.000000e+00,X") && !uses.starts("unary.f32(7,X")
					&& !uses.has("0xBFB99999A0000000");
				if (const auto scalar = is_tinted ? std::nullopt : find_scalar_field(uses))
				{
					set_field(surface, scalar == surface_sheen_scale ? surface_unknown28 : *scalar, entry.result);
					return;
				}

				if (!uses.first_phi())
				{
					unsupported("a chained surface value has no order");
				}

				auto field = surface_emissive_red;
				if (uses.starts("fmul(_,X"))
				{
					field = uses.has(",0x3FCB367A00000000") ? surface_subsurface_red : surface_red;
				}

				colors[field].emplace_back(*uses.first_phi(), entry.result);
			});

			if (colors[surface_red].empty())
			{
				std::swap(colors[surface_red], colors[surface_subsurface_red]);
			}

			const auto red = std::ranges::find_if(colors[surface_red], [&](const color_channel& channel)
			{
				return surface_uses(function, channel.second, [&](const instruction& user) { return !is_material(user); }).starts("fadd(X,_");
			});
			for (auto& [field, channels] : colors)
			{
				if (channels.size() != 3 && (channels.size() || field == surface_red))
				{
					unsupported(std::format("a chained surface color has {} values", channels.size()));
				}
			}

			const auto reversed = std::ranges::max(colors[surface_red] | std::views::keys) == red->first;
			for (auto& [field, channels] : colors)
			{
				std::ranges::sort(channels);
				for (std::size_t component = 0; component < channels.size(); component++)
				{
					set_field(surface, static_cast<surface_field>(field + component), channels[reversed ? 2 - component : component].second);
				}
			}
		}

		std::optional<std::string_view> get_default_value(const std::size_t field)
		{
			switch (field)
			{
			case surface_absorption_red:
			case surface_absorption_red + 1:
			case surface_absorption_red + 2:
			case surface_coverage:
			case surface_sheen_scale:
			case surface_unknown28:
			case surface_luminance:
			case surface_occlusion:
				return one;
			case surface_puddle_edge:
				return "-1.000000e+00";
			case surface_unknown38:
			case surface_type:
				return "0";
			case surface_normal_x:
			case surface_normal_y:
			case surface_red:
			case surface_red + 1:
			case surface_red + 2:
			case surface_metal:
			case surface_gloss:
			case surface_world_normal_x:
			case surface_world_normal_x + 1:
			case surface_world_normal_x + 2:
				return {};
			default:
				return zero;
			}
		}

		bool is_slice_store(const function_text& function, const dxil::code_slice& slice, const instruction& entry, const bool discards = false)
		{
			if (discards && entry.is_call("discard"))
			{
				return true;
			}

			const auto* pointer = entry.operation == "store" ? function.find(entry.operands.back()) : nullptr;
			return pointer && slice.values.contains(pointer->operation == "getelementptr" ? pointer->operands.front() : pointer->result);
		}

		bool has_slice_store(const function_text& function, const dxil::code_slice& slice, const std::size_t branch, const std::size_t join, const bool discards)
		{
			std::set<std::size_t> visited{branch, join};
			auto pending = function.blocks[branch].successors;
			while (!pending.empty())
			{
				const auto block = pending.back();
				pending.pop_back();
				if (!std::ranges::contains(slice.blocks, block) || !visited.emplace(block).second)
				{
					continue;
				}

				const auto& [instructions, successors] = std::tie(function.blocks[block].instructions, function.blocks[block].successors);
				if (std::ranges::any_of(instructions, [&](const instruction& entry) { return is_slice_store(function, slice, entry, discards); }))
				{
					return true;
				}

				pending.insert(pending.end(), successors.begin(), successors.end());
			}

			return false;
		}

		dxil::code_slice slice_with_stores(const function_text& function, const std::size_t last_block, dxil::value_set roots, const std::function<bool(const instruction&)>& is_before, const bool discards = false)
		{
			while (true)
			{
				auto slice = dxil::slice_block(function, last_block, {roots.begin(), roots.end()});
				const auto count = roots.size();
				dxil::for_each_instruction(function, [&](const instruction& entry)
				{
					if (is_slice_store(function, slice, entry, discards) && is_before(entry))
					{
						roots.insert(entry.operands.begin(), entry.operands.end());
					}
				});

				for (const auto& [branch, join] : slice.joins)
				{
					if (!slice.live_branches.contains(branch) && has_slice_store(function, slice, branch, join, discards))
					{
						const auto& operands = function.blocks[branch].instructions.back().operands;
						roots.insert(operands.begin(), operands.end());
						slice.live_branches.emplace(branch);
					}
				}

				if (roots.size() == count)
				{
					return slice;
				}
			}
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
					if (entry.result.empty() && entry.operation != "br" && entry.operation != "switch" && entry.operation != "store"
						&& entry.operation != "bufferStore.i32" && !entry.is_call("discard")) // virtual texture feedback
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

			shader.prelude = slice_with_stores(function, merge_block, std::move(roots), is_before, true);
		}

		bool has_material_discard(const lighting_shader& shader, const buffer_layout& layout)
		{
			const auto slice = slice_with_stores(*shader.function, shader.prelude.last_block, {}, [&](const instruction& entry)
			{
				return std::pair(entry.block, entry.position) < std::pair(shader.prelude.last_block, shader.position);
			}, true);
			return !read_slots(*shader.function, shader_game::sat, layout, [&](const instruction& entry) { return slice.values.contains(entry.result); }).textures.empty();
		}

		bool reads_input(const surface_shader& shader, const std::string_view name)
		{
			const auto input = std::ranges::find(shader.inputs, name, &dxil::signature_element::name);
			const auto index = std::to_string(input - shader.inputs.begin());
			auto result = false;
			dxil::for_each_instruction(*shader.function, [&](const instruction& entry)
			{
				result |= entry.operation.starts_with("loadInput") && entry.argument(1) == index;
			});
			return result;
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

			static const std::map<std::pair<int, int>, int> registers
			{
				{{1, 28}, 29}, {{1, 30}, 34}, {{1, 38}, 42}, {{1, 44}, 48}, {{1, 52}, 57}, {{1, 53}, 58}, {{1, 54}, 59}, {{1, 55}, 60}, {{1, 68}, 75},
				{{2, 77}, 78}, {{0, 0}, 0}, {{3, 0}, 0}, {{4, 0}, 0}, {{8, 0}, 0},
			};

			const auto entry = registers.find({binding.space, binding.lower_bound});
			if (entry == registers.end())
			{
				unsupported(std::format("resource t{},space{}", binding.lower_bound, binding.space));
			}

			return {binding.space, entry->second};
		}

		std::pair<int, int> get_target_constant(const int buffer, const int row, const int component)
		{
			if (buffer == 2 && (row == 5 || (row >= 7 && row <= 9) || (row >= 11 && row <= 13) || row == 16))
			{
				return {row, component};
			}

			static const std::map<int, int> rows{{4, 4}, {22, 21}, {25, 25}, {26, 28}, {131, 132}, {132, 133}, {133, 134}, {308, 340}, {413, 461}};
			if (const auto entry = rows.find(row); buffer == 3 && entry != rows.end())
			{
				return {entry->second, component};
			}

			static const std::map<std::pair<int, int>, std::pair<int, int>> values
			{
				{{23, 0}, {22, 1}}, {{23, 2}, {22, 2}}, {{23, 3}, {22, 0}}, {{167, 3}, {201, 3}}, {{327, 3}, {360, 3}}, {{391, 0}, {420, 2}}, {{450, 3}, {496, 3}}, {{453, 2}, {500, 0}}, {{453, 3}, {500, 1}},
			};
			if (const auto entry = values.find({row, component}); buffer == 3 && entry != values.end())
			{
				return entry->second;
			}

			unsupported(std::format("scene constant cb{}[{}].{}", buffer, row, "xyzw"[component]));
		}

		std::string replace_operand(const std::string& text, const std::string& operand, const std::string& replacement)
		{
			const auto position = text.rfind(operand);
			return text.substr(0, position) + replacement + text.substr(position + operand.size());
		}

		void collect_types(const std::string& header, const std::string& text, std::set<std::string>& types)
		{
			static const std::regex pattern("%(\"[^\"]+\"|struct\\.[\\w.]+)");
			for (std::sregex_iterator entry(text.begin(), text.end(), pattern); entry != std::sregex_iterator{}; ++entry)
			{
				const auto start = header.find(std::format("\n{} = type", entry->str()));
				if (start == std::string::npos)
				{
					continue;
				}

				const auto line = header.substr(start + 1, header.find('\n', start + 1) - start);
				if (types.emplace(line).second)
				{
					collect_types(header, line, types);
				}
			}
		}

		std::string add_resources(std::string footer, const dxil::resource_class type, const std::vector<shared_resource>& resources, std::int32_t range)
		{
			static const std::regex node_pattern("\n!([0-9]+) = ");
			static const std::regex resources_pattern("!dx\\.resources = !\\{!([0-9]+)\\}");
			auto node = 0;
			for (std::sregex_iterator entry(footer.begin(), footer.end(), node_pattern); entry != std::sregex_iterator{}; ++entry)
			{
				node = std::max(node, std::stoi((*entry)[1]));
			}

			const auto find_line = [&](const std::string& name)
			{
				const auto start = footer.find(std::format("\n!{} = ", name)) + 1;
				return std::pair(start, footer.find('\n', start));
			};

			std::smatch match;
			std::regex_search(footer, match, resources_pattern);
			const auto lists = find_line(match[1]);
			const std::regex list_pattern(std::format("!\\{{(?:[!\\w]+, ){{{}}}!([0-9]+)", static_cast<int>(type)));
			const auto line = footer.substr(lists.first, lists.second - lists.first);
			if (!std::regex_search(line, match, list_pattern))
			{
				unsupported("the lighting shader has no resource list");
			}

			const auto end = find_line(match[1]).second;

			std::string links;
			std::string nodes;
			for (const auto& resource : resources)
			{
				auto properties = resource.properties;
				if (properties != "null")
				{
					nodes += std::format("!{} = {}\n", ++node, properties);
					properties = std::format("!{}", node);
				}

				links += std::format(", !{}", ++node);
				nodes += std::format("!{} = !{{i32 {}, {}, {}}}\n", node, range++, resource.declaration, properties);
			}

			footer.insert(footer.rfind('}', end), links);
			return footer + nodes;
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
				addresses(find_addresses(*material_.function, shader_game::t10)), bindings(dxil::read_bindings(lighting_.function->footer))
			{
				for (const auto& [binding, range] : dxil::read_bindings(material_.function->footer))
				{
					this->ranges.emplace(std::pair(static_cast<int>(binding.type), range), binding);
				}
			}

			std::string write()
			{
				const auto surface = this->write_material();
				const auto body = this->material.unlit ? this->write_unlit(surface) : this->write_lighting(surface);
				const auto& function = *this->lighting.function;
				std::set<std::string> types;
				auto footer = function.footer;
				for (const auto& [type, resources] : this->added)
				{
					const auto range = std::ranges::count_if(this->bindings, [&](const auto& binding) { return binding.first.type == type; }) - resources.size();
					footer = add_resources(footer, type, resources, static_cast<std::int32_t>(range));
				}

				for (const auto& resource : this->added | std::views::values | std::views::join)
				{
					std::ranges::copy_if(resource.types, std::inserter(types, types.end()), [&](const std::string& type) { return !function.header.contains("\n" + type); });
				}

				return function.header.substr(function.header.find("target datalayout")) + dxil::copy_types(*this->material.function, function)
					+ (types | std::views::join | std::ranges::to<std::string>())
					+ function.definition + "\n" + body + "}\n\n" + dxil::copy_declarations(*this->material.function, function, this->operations)
					+ footer;
			}

		private:
			const material_shader& material;
			const lighting_shader& lighting;
			const slot_route& route;
			address_map addresses;
			std::vector<std::pair<dxil::resource_binding, std::int32_t>> bindings;
			std::map<std::pair<int, int>, dxil::resource_binding> ranges;
			std::set<std::string> operations;
			std::string arrays;
			std::map<dxil::resource_class, std::vector<shared_resource>> added;

			static std::string material_name(const std::string& value)
			{
				return value.starts_with('%') ? "%m" + value.substr(1) : value;
			}

			static std::string lighting_name(const std::string& value)
			{
				return "%d" + value.substr(1);
			}

			const std::pair<dxil::resource_binding, std::int32_t>& find_binding(const dxil::resource_class type, const std::optional<std::int32_t> kind, const dxil::resource_slot& slot)
			{
				const auto bound = std::ranges::find_if(this->bindings, [&](const auto& binding)
				{
					return binding.first.type == type && (!kind || binding.first.kind == *kind) && binding.first.space == slot.space
						&& binding.first.lower_bound == slot.lower_bound;
				});

				const auto shared = this->lighting.shared.find({type, kind.value_or(-1), slot.space, slot.lower_bound});
				if (bound == this->bindings.end() && shared != this->lighting.shared.end())
				{
					const auto range = std::ranges::count_if(this->bindings, [&](const auto& binding) { return binding.first.type == type; });
					this->added[type].emplace_back(shared->second);
					return this->bindings.emplace_back(dxil::resource_binding{.type = type, .kind = *kind, .space = slot.space, .lower_bound = slot.lower_bound}, static_cast<std::int32_t>(range));
				}

				if (bound == this->bindings.end())
				{
					unsupported(std::format("the lighting shader has no resource {}:{},space{}", static_cast<int>(type), slot.lower_bound, slot.space));
				}

				return *bound;
			}

			std::string write_buffer_handle(const std::string& name, const dxil::resource_class type, const dxil::resource_slot& slot)
			{
				return std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 {}, i32 {}, i32 {}, i1 false)\n", name,
					static_cast<int>(type), this->find_binding(type, {}, slot).second, slot.lower_bound);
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
				const auto address = index ? std::to_string(*index - source.lower_bound + target.lower_bound) : material_name(std::string(entry.argument(3)));
				return std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 {}, i32 {}, i32 {}, i1 {})\n", name, type, bound.second,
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
				const auto [target_row, target_component] = get_target_constant(binding.lower_bound, static_cast<int>(*row), static_cast<int>(*component));
				const auto name = material_name(entry.result);
				this->operations.emplace(load.operation);
				return std::format("  {}.sat_row = {}\n", name, replace_operand(dxil::replace_values(load.body, material_name), std::format("i32 {})", *row), std::format("i32 {})", target_row)))
					+ std::format("  {} = extractvalue {} {}.sat_row, {}\n", name, load.body.substr(load.body.find("%dx.types.CBufRet"), 21), name, target_component);
			}

			std::string write_material_load(const instruction& entry, const buffer_address& address, const std::string& text) const
			{
				auto offset = address.offset;
				if (offset >= buffer_header_size)
				{
					const auto& source = find_entry(this->material.layout, offset);
					const auto& slots = address.layer.empty() ? (source.texture ? this->route.textures : this->route.constants)
						: (source.texture ? this->route.layer_textures : this->route.layer_constants);
					const auto slot = slots.at(source.slot);
					offset = get_offset(this->route.layout, source.texture, slot) + offset - source.offset;
				}

				const auto name = material_name(entry.result);
				std::string result;
				if (address.layer.empty())
				{
					result = std::format("  {}.sat_address = add i32 %material.base, {}\n", name, offset);
				}
				else
				{
					result = std::format("  {0}.sat_layer = mul i32 {1}, {2}\n  {0}.sat_offset = add i32 {0}.sat_layer, {3}\n  {0}.sat_address = add i32 %material.base, {0}.sat_offset\n", name,
						material_name(address.layer), this->route.layout.stride, offset);
				}

				return result + std::format("  {} = {}\n", name, replace_operand(text, std::format("i32 {}, i32 undef)", material_name(std::string(entry.argument(2)))),
					std::format("i32 {}.sat_address, i32 undef)", name)));
			}

			std::string write_instruction(const instruction& entry)
			{
				const auto text = dxil::replace_values(entry.body, material_name);
				if (entry.operation == "alloca")
				{
					this->arrays += std::format("  {} = {}\n", material_name(entry.result), text);
					return {};
				}

				if (entry.operation == "store")
				{
					return std::format("  {}\n", text);
				}

				if (entry.body.contains('@') && !entry.body.contains("@dx.op."))
				{
					unsupported("constant arrays");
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
				return text;
			}

			std::string write_sheen() const
			{
				const auto& [exponent, type] = std::tie(this->material.surface[surface_sheen_exponent], this->material.surface[surface_type]);
				auto text = type.empty() ? std::string{} : std::format("  %type.is37 = icmp eq i32 {0}, 37\n  %type.is41 = icmp eq i32 {0}, 41\n"
					"  %type.first = select i1 %type.is37, i32 8, i32 {0}\n  %type.converted = select i1 %type.is41, i32 10, i32 %type.first\n", material_name(type));
				return exponent.empty() ? text : text + std::format("  %sheen.offset = fsub fast float 5.000000e+00, {}\n  %sheen.width = fmul fast float %sheen.offset, 2.500000e-01\n",
					material_name(exponent));
			}

			std::string write_material()
			{
				const auto& function = *this->material.function;
				auto text = this->write_prologue() + std::format("  br label %m{}\n", function.blocks[this->material.code.blocks.front()].name);
				for (const auto index : this->material.code.blocks)
				{
					text += std::format("\nm{}:\n", function.blocks[index].name);
					for (const auto& entry : function.blocks[index].instructions)
					{
						if (this->material.code.values.contains(entry.result) || ((index != this->material.code.last_block || entry.position < this->material.position) && is_slice_store(function, this->material.code, entry)))
						{
							text += this->write_instruction(entry);
						}
					}

					text += this->write_branch(index);
				}

				return text + "\ndsheen:\n" + this->write_sheen() + "  br label %dcont\n\ndcont:\n";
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

				const auto& decal_masks = this->lighting.decal_masks;
				const auto mask = decal_masks.products.find(entry.result);
				if (this->material.squared_decal_masks && !decal_masks.squared && mask != decal_masks.products.end())
				{
					return std::format("  %k{} = {}\n  {} = fmul fast float %k{}, {}\n", entry.result.substr(1),
						dxil::replace_values(entry.body, replace), lighting_name(entry.result), entry.result.substr(1), replace(mask->second));
				}

				auto text = dxil::replace_values(entry.body, [&](const std::string& value)
				{
					const auto unoccluded = this->lighting.unoccluded.find(value);
					return this->material.specular_occlusion && unoccluded != this->lighting.unoccluded.end() ? lighting_name(unoccluded->second) : replace(value);
				});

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
				const auto& value = this->material.surface[field];
				if (field == surface_sheen_exponent)
				{
					return value.empty() ? std::string(zero) : "%sheen.width";
				}

				if (field == surface_type && !value.empty())
				{
					return "%type.converted";
				}

				return value.empty() ? std::string(get_default_value(field).value()) : material_name(value);
			}

			std::string write_unlit(const std::string& material_code)
			{
				auto text = "dentry:\n" + this->arrays + material_code;
				std::set<std::pair<unsigned int, unsigned int>> outputs;
				dxil::for_each_instruction(*this->lighting.function, [&](const instruction& entry)
				{
					if (!entry.operation.starts_with("storeOutput."))
					{
						return;
					}

					const auto target = parse_index(entry.argument(1)).value();
					const auto component = parse_index(entry.argument(3)).value();
					if (outputs.emplace(target, component).second)
					{
						const auto value = target ? std::string(entry.operation == "storeOutput.i32" ? "0" : zero) : material_name(this->material.output[component]);
						text += std::format("  {}{})\n", entry.body.substr(0, entry.body.rfind(' ') + 1), value);
						this->operations.emplace(entry.operation);
					}
				});

				return text + "  ret void\n";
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
					text += std::format("{}d{}:\n{}", i ? "\n" : "", blocks[i].name, i ? std::string{} : this->arrays);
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
							|| is_slice_store(*this->lighting.function, prelude, entry, true))
						{
							text += this->write_lighting_instruction(entry, before ? dxil::value_map{} : surface);
						}
					}
				}

				return text;
			}
		};

		buffer_layout make_layout(const std::span<const unsigned int> constants, const std::span<const unsigned int> textures, const std::span<const unsigned int> layer_constants,
			const std::span<const unsigned int> layer_textures, const shader_game game, const unsigned int layer_count)
		{
			buffer_layout layout{};
			auto offset = buffer_header_size;
			const auto add = [&](const std::span<const unsigned int> mask, const unsigned int first, const bool texture)
			{
				for (auto bit = 0u; bit < mask.size() * 32; bit++)
				{
					if (mask[bit / 32] & 0x80000000u >> bit % 32)
					{
						layout.entries.emplace_back(offset, static_cast<unsigned char>(first + bit), texture);
						offset += texture ? texture_size : constant_size;
					}
				}
			};

			add(constants, 0, false);
			add(textures, 0, true);
			const auto base_size = offset;
			for (auto layer = 0u; layer < layer_count; layer++)
			{
				add(layer_constants, game == shader_game::t10 ? 0x67 + layer * 0x0A : 0x5A + layer * 0x0B, false);
				add(layer_textures, game == shader_game::t10 ? 0x52 + layer * 0x0E : 0x47 + layer * 0x10, true);
			}

			layout.stride = layer_count ? (offset - base_size) / layer_count : 0;
			layout.layer_count = layer_count;
			return layout;
		}

		bool is_unlit(const function_text& function)
		{
			auto unlit = true;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				unlit &= entry.operation != "fadd" || entry.argument(1) != "0xBFB99999A0000000";
			});
			return unlit;
		}

		std::pair<std::size_t, std::size_t> find_unlit_output(const function_text& function, std::array<std::string, 4>& output)
		{
			const instruction* first{};
			auto discards = false;
			dxil::for_each_instruction(function, [&](const instruction& entry)
			{
				discards |= entry.is_call("discard");
				if (!entry.is_call("storeOutput.f32") || entry.argument(1) != "0")
				{
					return;
				}

				first = first ? first : &entry;
				auto& value = output[parse_index(entry.argument(3)).value()];
				if (entry.block != first->block || !value.empty())
				{
					unsupported("the unlit shader has two outputs");
				}

				value = entry.argument(4);
			});

			if (!first || std::ranges::contains(output, std::string{}) || (discards && output[3] != zero))
			{
				unsupported("the unlit shader has an unknown output");
			}

			return {first->block, first->position};
		}

		std::pair<std::size_t, std::size_t> find_surface(const function_text& function, const shader_game game, surface_values& surface, bool& coat)
		{
			const auto merge = find_merge(function, game, coat);
			if (!merge)
			{
				return find_plain_surface(function, game, surface);
			}

			const auto block = find_merge_surface(function, game, *merge, surface);
			const auto& instructions = function.blocks[block].instructions;
			return {block, std::ranges::find_if(instructions, [](const instruction& entry) { return entry.operation != "phi"; })->position};
		}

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

		bool has_ambient_occlusion(const function_text& function, const std::string& occlusion)
		{
			if (!occlusion.starts_with('%'))
			{
				return true;
			}

			for (const auto& value : find_blended_values(function, occlusion))
			{
				const auto users = dxil::find_users(function, value);
				if (std::ranges::any_of(users, [](const instruction* user) { return user->operation == "phi"; }))
				{
					continue;
				}

				for (const auto* user : users)
				{
					if ((user->is_call("binary.f32") && user->argument(0) == "36" && user->operands.size() == 2)
						|| (user->operation == "fcmp" && user->operands.size() == 2))
					{
						return true;
					}
				}
			}

			return false;
		}

		dxil::value_map find_unoccluded_values(const function_text& function, const std::string& occlusion)
		{
			dxil::value_map unoccluded;
			for (const auto& value : find_blended_values(function, occlusion))
			{
				for (const auto* user : dxil::find_users(function, value))
				{
					if (user->operation != "fcmp" || user->operands.size() != 2) // material against screen occlusion
					{
						continue;
					}

					if (!unoccluded.empty())
					{
						unsupported("the lighting shader has two ambient terms");
					}

					const auto& source = function.blocks[user->block];
					for (const auto next : source.successors)
					{
						for (const auto& entry : function.blocks[next].instructions)
						{
							const auto input = std::ranges::find(entry.inputs, source.name, &dxil::phi_input::block);
							if (input != entry.inputs.end())
							{
								unoccluded.emplace(entry.result, input->value);
							}
						}
					}

					const auto& screen = user->operands[user->operands[0] == value];
					for (const auto* minimum : dxil::find_users(function, value))
					{
						if (minimum->is_call("binary.f32") && minimum->argument(0) == "36" && std::ranges::contains(minimum->operands, screen))
						{
							unoccluded.emplace(minimum->result, screen);
						}
					}

					if (unoccluded.size() != 5)
					{
						unsupported("the lighting shader has an unknown ambient term");
					}
				}
			}

			return unoccluded;
		}

		bool is_zero_value(const function_text& function, const std::string& value)
		{
			const auto* const entry = function.find(value);
			return value == zero || (entry && entry->operation == "fmul" && (entry->argument(0) == zero || entry->argument(1) == zero));
		}

		bool is_live(const instruction& entry)
		{
			return entry.result.empty() || entry.operation.starts_with("texture") || entry.operation == "atomicBinOp.i32";
		}
	}

	buffer_layout make_source_layout(const MaterialBufferLayout& source)
	{
		return make_layout(source.constantMask, source.textureMask, {&source.layerConstantMask, 1}, {&source.layerTextureMask, 1}, shader_game::t10, source.layerCount);
	}

	buffer_layout make_target_layout(const std::array<unsigned int, 8>& masks, const unsigned int layer_count)
	{
		const std::span words(masks);
		return make_layout(words.subspan(0, 3), words.subspan(3, 3), words.subspan(6, 1), words.subspan(7, 1), shader_game::sat, layer_count);
	}

	material_shader read_material_shader(const std::string_view container, const buffer_layout& layout, const bool blended)
	{
		material_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.layout = layout;
		shader.inputs = shader.function->read_signature("Input");
		shader.unlit = blended && is_unlit(*shader.function);
		auto splice = std::pair(std::size_t{}, std::size_t{});
		if (shader.unlit)
		{
			splice = find_unlit_output(*shader.function, shader.output);
		}
		else if (const auto block = find_chained_block(*shader.function))
		{
			splice.first = *block;
			find_chained_surface(*shader.function, *block, shader.surface);
		}
		else
		{
			splice = find_surface(*shader.function, shader_game::t10, shader.surface, shader.coat);
		}

		shader.position = splice.second;
		shader.specular_occlusion = !shader.unlit && !shader.surface[surface_occlusion].empty() && !has_ambient_occlusion(*shader.function, shader.surface[surface_occlusion]);
		shader.sharpened_probes = !dxil::find_probe_glosses(*shader.function).empty();
		shader.squared_decal_masks = dxil::find_decal_mask_term(*shader.function).squared;

		dxil::value_set roots;
		const auto is_value = [](const std::string& value) { return value.starts_with('%'); };
		std::ranges::copy_if(shader.surface, std::inserter(roots, roots.end()), is_value);
		std::ranges::copy_if(shader.output, std::inserter(roots, roots.end()), is_value);
		shader.code = slice_with_stores(*shader.function, splice.first, std::move(roots), [&](const instruction& entry)
		{
			return entry.block != splice.first || entry.position < splice.second;
		});
		shader.slots = read_slots(*shader.function, shader_game::t10, layout, [&](const instruction& entry) { return shader.code.values.contains(entry.result); });
		return shader;
	}

	lighting_shader read_lighting_shader(const std::string_view container, const buffer_layout& layout)
	{
		lighting_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.inputs = shader.function->read_signature("Input");
		const auto splice = find_surface(*shader.function, shader_game::sat, shader.surface, shader.coat);
		shader.position = splice.second;
		shader.decal_masks = dxil::find_decal_mask_term(*shader.function);
		shader.unoccluded = find_unoccluded_values(*shader.function, shader.surface[surface_occlusion]);
		shader.probe_glosses = dxil::find_probe_glosses(*shader.function);
		find_lighting_prelude(shader, splice.first);
		if (has_material_discard(shader, layout))
		{
			unsupported("the donor material has an alpha test");
		}

		if (std::ranges::any_of(shader.surface, [&](const std::string& value) { return shader.prelude.values.contains(value); }))
		{
			unsupported("the donor uses the surface before the lighting");
		}

		std::vector<std::string> roots;
		const std::unordered_set<std::size_t> blocks(shader.prelude.blocks.begin(), shader.prelude.blocks.end());
		const auto is_after = [&](const instruction& entry)
		{
			return !blocks.contains(entry.block) || (entry.block == shader.prelude.last_block && entry.position >= shader.position);
		};
		dxil::for_each_instruction(*shader.function, [&](const instruction& entry)
		{
			if (is_after(entry) && is_live(entry))
			{
				std::ranges::copy(entry.operands, std::back_inserter(roots));
			}
		});

		const auto resolve = [&](const std::string& value) { return std::ranges::contains(shader.surface, value) ? std::string{} : value; };
		const auto live = dxil::collect_values(*shader.function, roots, resolve);
		shader.slots = read_slots(*shader.function, shader_game::sat, layout, [&](const instruction& entry)
		{
			return live.contains(entry.result) && (is_after(entry) || shader.prelude.values.contains(entry.result));
		});
		return shader;
	}

	buffer_slots read_buffer_slots(const std::string_view container, const buffer_layout& layout)
	{
		return read_slots(*dxil::parse_function(dxil::disassemble(container)), shader_game::sat, layout, [](const instruction&) { return true; });
	}

	std::optional<std::size_t> get_splice_cost(const material_shader& material, const lighting_shader& lighting)
	{
		if (material.unlit)
		{
			return 0;
		}

		if (material.coat != lighting.coat || (reads_input(material, "LMAPCOORDS0") && !reads_input(lighting, "LMAPCOORDS0")))
		{
			return {};
		}

		std::size_t cost{};
		for (std::size_t field = 0; field < surface_field_count; field++)
		{
			const auto missing = material.surface[field].empty();
			if (missing == lighting.surface[field].empty())
			{
				continue;
			}

			if (missing && !get_default_value(field))
			{
				return {};
			}

			cost += missing || field == surface_type || is_zero_value(*material.function, material.surface[field]) ? 1 : 100;
		}

		return cost;
	}

	shared_resources read_shared_resources(const lighting_shader& shader)
	{
		static const std::regex pattern("\n![0-9]+ = !\\{i32 [0-9]+, ([^\n]*, i32 (\\d+), i32 (\\d+), i32 -?\\d+, i32 (\\d+), i32 \\d+), (null|!\\d+)\\}");
		static const std::regex sampler_pattern("\n![0-9]+ = !\\{i32 [0-9]+, (%struct\\.Sampler[^\n]*, i32 (\\d+), i32 (\\d+), i32 \\d+, i32 (\\d+)), null\\}");
		shared_resources resources;
		const auto& footer = shader.function->footer;
		for (std::sregex_iterator entry(footer.begin(), footer.end(), pattern); entry != std::sregex_iterator{}; ++entry)
		{
			auto properties = (*entry)[5].str();
			if (properties != "null")
			{
				const auto start = footer.find(std::format("\n{} = ", properties)) + properties.size() + 4;
				properties = footer.substr(start, footer.find('\n', start) - start);
			}

			const resource_key key{dxil::resource_class_srv, std::stoi((*entry)[4]), std::stoi((*entry)[2]), std::stoi((*entry)[3])};
			auto& resource = resources[key];
			resource = {.declaration = (*entry)[1].str(), .properties = properties};
			collect_types(shader.function->header, resource.declaration, resource.types);
		}

		for (std::sregex_iterator entry(footer.begin(), footer.end(), sampler_pattern); entry != std::sregex_iterator{}; ++entry)
		{
			const resource_key key{dxil::resource_class_sampler, std::stoi((*entry)[4]), std::stoi((*entry)[2]), std::stoi((*entry)[3])};
			auto& resource = resources[key];
			resource = {.declaration = (*entry)[1].str(), .properties = "null"};
			collect_types(shader.function->header, resource.declaration, resource.types);
		}

		return resources;
	}

	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const slot_route& route)
	{
		return shader_writer(material, lighting, route).write();
	}
}
