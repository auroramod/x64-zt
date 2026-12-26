#include <std_include.hpp>

#include "../include.hpp"
#include "material_splice.hpp"

#include <formats/shaders/dxil.hpp>

namespace zonetool::iw8::converter::iw9::material
{
	std::string material_reader::resolve(const std::string& value) const
	{
		const auto entry = std::ranges::find(this->loop_values, value, &std::pair<std::string, std::string>::first);
		if (entry != this->loop_values.end())
		{
			return this->resolve(entry->second);
		}

		const auto* cast = this->function.find(value);
		if (!cast || !cast->is_call("bitcastI32toF32"))
		{
			return value;
		}

		const auto source = this->resolve(std::string(cast->argument(1)));
		const auto* source_cast = this->function.find(source);
		return source_cast && source_cast->is_call("bitcastF32toI32") ? this->resolve(std::string(source_cast->argument(1))) : value;
	}

	dxil::value_set material_reader::slice(const std::vector<std::string>& roots) const
	{
		dxil::value_set values;
		auto pending = roots;
		while (!pending.empty())
		{
			const auto value = this->resolve(pending.back());
			pending.pop_back();
			const auto* entry = this->function.find(value);
			if (entry && values.emplace(value).second)
			{
				pending.insert(pending.end(), entry->operands.begin(), entry->operands.end());
			}
		}

		return values;
	}

	namespace
	{
		constexpr std::string_view zero = "0.000000e+00";
		constexpr std::string_view one = "1.000000e+00";

		using dxil::function_text;
		using dxil::instruction;
		using dxil::value_set;

		[[noreturn]] void unsupported(const std::string& what)
		{
			throw std::runtime_error(what);
		}

		template <typename T>
		void for_each_instruction(const function_text& function, T&& callback)
		{
			for (const auto& block : function.blocks)
			{
				for (const auto& entry : block.instructions)
				{
					callback(entry);
				}
			}
		}

		bool contains(const instruction& entry, const std::string_view text)
		{
			return entry.body.find(text) != std::string::npos;
		}

		bool is_unary(const instruction* entry, const std::string_view operation)
		{
			return entry && entry->is_call("unary.f32") && entry->argument(0) == operation;
		}

		bool is_arithmetic(const instruction* entry)
		{
			return entry && (entry->operation == "fadd" || entry->operation == "fsub" || entry->operation == "fmul");
		}

		std::vector<const instruction*> get_users(const function_text& function, const std::string& value)
		{
			std::vector<const instruction*> users;
			if (const auto entry = function.users.find(value); entry != function.users.end())
			{
				std::ranges::copy_if(entry->second, std::back_inserter(users), [](const instruction* user) { return !user->result.empty(); });
			}

			return users;
		}

		const instruction* find_first(const function_text& function, const std::string_view argument)
		{
			return function.find(std::string(argument));
		}

		std::string get_value_argument(const instruction& entry)
		{
			return entry.arguments.at(entry.argument(0).starts_with('%') ? 0 : 1);
		}

		std::optional<std::string> get_negated(const function_text& function, const std::string& value)
		{
			const auto* entry = function.find(value);
			if (!entry || entry->operation != "fsub" || !entry->argument(0).starts_with("-0.0"))
			{
				return std::nullopt;
			}

			return entry->arguments.at(1);
		}

		bool is_normal_length(const function_text& function, const instruction& entry)
		{
			constexpr std::string_view normal_scale = "0x3FE3333340000000";
			if (!entry.is_call("dot2.f32") || entry.argument(1) != entry.argument(3) || entry.argument(2) != entry.argument(4))
			{
				return false;
			}

			return std::ranges::any_of(get_users(function, entry.result), [&](const instruction* user)
			{
				return contains(*user, normal_scale) || (user->operation == "fsub"
					&& std::ranges::any_of(get_users(function, user->result), [&](const instruction* next) { return contains(*next, normal_scale); }));
			});
		}

		void find_metal_and_albedo(const function_text& function, material_roles& roles)
		{
			constexpr std::string_view metal_bias = "0xBFB99999A0000000";
			const instruction* biased = nullptr;
			for_each_instruction(function, [&](const instruction& entry)
			{
				biased = !biased && !entry.result.empty() && contains(entry, metal_bias) ? &entry : biased;
			});

			if (!biased)
			{
				unsupported("no metalness");
			}

			if (biased->is_call("tertiary.f32"))
			{
				roles.metal = biased->arguments.at(1);
				roles.metal_scale = biased->arguments.at(2);
			}
			else
			{
				roles.metal = biased->arguments.at(biased->argument(1) == metal_bias ? 0 : 1);
			}

			std::vector<std::string> albedo;
			for (const auto* saturated : get_users(function, biased->result))
			{
				for (const auto* scaled : is_unary(saturated, "7") ? get_users(function, saturated->result) : std::vector<const instruction*>{})
				{
					for (const auto* used : is_arithmetic(scaled) && contains(*scaled, "0x3FF1C71C") ? get_users(function, scaled->result) : std::vector<const instruction*>{})
					{
						if (used->is_call("tertiary.f32") && used->argument(1) == scaled->result)
						{
							albedo.emplace_back(used->arguments.at(2));
						}
					}
				}
			}

			if (albedo.size() != 3)
			{
				unsupported("no albedo");
			}

			roles.red = albedo[0];
			roles.green = albedo[1];
			roles.blue = albedo[2];
		}

		void find_gloss(const function_text& function, material_roles& roles)
		{
			for_each_instruction(function, [&](const instruction& entry)
			{
				const auto* sum = is_unary(&entry, "24") ? find_first(function, entry.argument(1)) : nullptr;
				if (!roles.gloss.empty() || !sum || sum->operation != "fadd" || (sum->argument(0) != one && sum->argument(1) != one))
				{
					return;
				}

				const auto gloss = get_negated(function, get_value_argument(*sum));
				const auto* saturated = gloss ? function.find(*gloss) : nullptr;
				if (is_unary(saturated, "7"))
				{
					roles.gloss = saturated->arguments.at(1);
				}
			});

			if (roles.gloss.empty())
			{
				unsupported("no gloss");
			}
		}

		std::vector<std::string> find_occlusion_candidates(const function_text& function)
		{
			std::vector<std::string> candidates;
			for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.operation != "add" || entry.argument(1) != "532487669")
				{
					return;
				}

				const auto* shift = find_first(function, entry.argument(0));
				const auto* cast = shift ? find_first(function, shift->argument(0)) : nullptr;
				const auto* sum = cast && cast->operands.size() ? function.find(cast->operands.front()) : nullptr;
				const auto value = sum && sum->operation == "fadd" ? get_negated(function, get_value_argument(*sum)) : std::nullopt;
				if (value && std::ranges::find(candidates, *value) == candidates.end())
				{
					candidates.emplace_back(*value);
				}
			});

			return candidates;
		}

		std::optional<std::size_t> find_first_loop(const function_text& function)
		{
			std::optional<std::size_t> head;
			for (std::size_t i = 0; i < function.blocks.size(); i++)
			{
				for (const auto successor : function.blocks[i].successors)
				{
					if (successor <= i)
					{
						head = std::min(head.value_or(successor), successor);
					}
				}
			}

			return head;
		}

		void find_decal_loop(material_reader& reader)
		{
			const auto head = find_first_loop(reader.function);
			const auto bindings = dxil::read_bindings(reader.function.footer);
			const auto has_decals = std::ranges::any_of(bindings, [](const auto& entry)
			{
				return entry.first.type == dxil::resource_class_srv && entry.first.lower_bound == 57;
			});

			auto has_mask = false;
			for (std::size_t i = 0; head && i < *head; i++)
			{
				has_mask |= std::ranges::any_of(reader.function.blocks[i].instructions, [](const instruction& entry)
				{
					return contains(entry, "i32 1023)") || contains(entry, ", 1023");
				});
			}

			if (!has_decals || !has_mask)
			{
				return;
			}

			reader.decal_loop = head;
			for (const auto& entry : reader.function.blocks[*head].instructions)
			{
				for (const auto& input : entry.inputs)
				{
					const auto block = std::ranges::find(reader.function.blocks, input.block, &dxil::basic_block::name);
					if (static_cast<std::size_t>(block - reader.function.blocks.begin()) < *head)
					{
						reader.loop_values.emplace_back(entry.result, input.value);
					}
				}
			}
		}

		std::string find_occlusion(const material_reader& reader, const material_roles& roles)
		{
			const auto candidates = find_occlusion_candidates(reader.function);
			for (const auto& candidate : candidates)
			{
				if (reader.resolve(candidate) != candidate)
				{
					return reader.resolve(candidate);
				}
			}

			const auto surface = reader.slice({roles.normal_x, roles.normal_y, roles.gloss});
			std::string fallback;
			for (const auto& candidate : candidates)
			{
				const auto values = reader.slice({candidate});
				const auto sampled = std::ranges::any_of(values, [&](const std::string& value)
				{
					return surface.contains(value) && reader.function.find(value)->operation.starts_with("sample");
				});

				if (!sampled)
				{
					continue;
				}

				if (!values.contains(roles.normal_x) && !values.contains(roles.normal_y))
				{
					return reader.resolve(candidate);
				}

				fallback = fallback.empty() ? candidate : fallback;
			}

			if (fallback.empty())
			{
				unsupported("no occlusion");
			}

			return reader.resolve(fallback);
		}

		std::string find_luminance(const material_reader& reader, const material_roles& roles)
		{
			const auto& function = reader.function;
			std::vector<std::string> candidates;
			for_each_instruction(function, [&](const instruction& entry)
			{
				if (!entry.is_call("dot3.f32") || !contains(entry, "0x3FCB367A") || entry.block >= reader.decal_loop.value_or(function.blocks.size()))
				{
					return;
				}

				auto packed = false;
				auto value = entry.result;
				for (auto step = 0; step < 7; step++)
				{
					const auto users = get_users(function, value);
					if (users.empty())
					{
						return;
					}

					value = users.front()->result;
					packed |= users.front()->is_call("bitcastF32toI32");
					if (packed && is_unary(users.front(), "7"))
					{
						candidates.emplace_back(value);
						return;
					}
				}
			});

			if (!reader.decal_loop)
			{
				if (candidates.size() != 1)
				{
					unsupported("no decal loop");
				}

				return candidates.front();
			}

			const auto known = roles.values();
			for (const auto& [name, value] : reader.loop_values)
			{
				if (!function.find(value) || std::ranges::any_of(known, [&](const std::string* role) { return *role == value; }))
				{
					continue;
				}

				const auto values = reader.slice({value});
				if (std::ranges::any_of(candidates, [&](const std::string& candidate) { return values.contains(candidate); }))
				{
					return reader.resolve(value);
				}
			}

			unsupported("no luminance");
		}

		material_roles find_roles(const material_reader& reader)
		{
			material_roles roles{};
			for_each_instruction(reader.function, [&](const instruction& entry)
			{
				if (!is_normal_length(reader.function, entry))
				{
					return;
				}

				if (!roles.normal_x.empty())
				{
					unsupported("more than one normal");
				}

				roles.normal_x = reader.resolve(entry.arguments.at(1));
				roles.normal_y = reader.resolve(entry.arguments.at(2));
			});

			if (roles.normal_x.empty())
			{
				unsupported("no normal");
			}

			find_metal_and_albedo(reader.function, roles);
			find_gloss(reader.function, roles);
			roles.metal = reader.resolve(roles.metal);
			roles.gloss = reader.resolve(roles.gloss);
			roles.red = reader.resolve(roles.red);
			roles.green = reader.resolve(roles.green);
			roles.blue = reader.resolve(roles.blue);
			roles.occlusion = find_occlusion(reader, roles);
			roles.luminance = find_luminance(reader, roles);
			return roles;
		}

		std::size_t find_last_role_block(const function_text& function, const material_roles& roles)
		{
			const auto dominators = function.read_dominators();
			std::size_t last = 0;
			for (const auto* value : roles.values())
			{
				const auto* entry = function.find(*value);
				if (entry && std::ranges::count(dominators[entry->block], true) > std::ranges::count(dominators[last], true))
				{
					last = entry->block;
				}
			}

			for (const auto* value : roles.values())
			{
				const auto* entry = function.find(*value);
				if (entry && !dominators[last][entry->block])
				{
					unsupported("a material value is conditional");
				}
			}

			return last;
		}

		std::vector<std::size_t> find_region(const function_text& function, const std::size_t last)
		{
			std::set<std::size_t> region{last};
			for (auto changed = true; changed;)
			{
				changed = false;
				for (std::size_t i = 0; i < function.blocks.size(); i++)
				{
					changed |= std::ranges::any_of(function.blocks[i].successors, [&](const std::size_t next) { return region.contains(next); })
						&& region.emplace(i).second;
				}
			}

			for (const auto block : region)
			{
				if (block != last && std::ranges::any_of(function.blocks[block].successors, [&](const std::size_t next) { return !region.contains(next); }))
				{
					unsupported("the material region has an exit");
				}
			}

			return {region.begin(), region.end()};
		}

		std::map<std::size_t, std::set<std::size_t>> find_branch_spans(const function_text& function, const std::vector<std::size_t>& region, const std::size_t last)
		{
			const std::set<std::size_t> all(region.begin(), region.end());
			std::map<std::size_t, std::set<std::size_t>> post_dominators;
			for (const auto block : region)
			{
				post_dominators[block] = block == last ? std::set{last} : all;
			}

			for (auto changed = true; changed;)
			{
				changed = false;
				for (const auto block : region | std::views::reverse)
				{
					if (block == last)
					{
						continue;
					}

					auto merged = all;
					for (const auto next : function.blocks[block].successors)
					{
						std::erase_if(merged, [&](const std::size_t entry) { return !post_dominators[next].contains(entry); });
					}

					merged.emplace(block);
					if (merged != post_dominators[block])
					{
						post_dominators[block] = std::move(merged);
						changed = true;
					}
				}
			}

			std::map<std::size_t, std::set<std::size_t>> spans;
			for (const auto block : region)
			{
				const auto& successors = function.blocks[block].successors;
				if (block == last || std::set(successors.begin(), successors.end()).size() < 2)
				{
					continue;
				}

				auto merge = last;
				for (const auto candidate : post_dominators[block])
				{
					if (candidate != block && post_dominators[candidate].size() > post_dominators[merge].size())
					{
						merge = candidate;
					}
				}

				auto& span = spans[block];
				auto pending = successors;
				while (!pending.empty())
				{
					const auto next = pending.back();
					pending.pop_back();
					if (span.emplace(next).second && next != merge)
					{
						pending.insert(pending.end(), function.blocks[next].successors.begin(), function.blocks[next].successors.end());
					}
				}
			}

			return spans;
		}

		void find_values(const material_reader& reader, material_shader& shader)
		{
			const auto& function = reader.function;
			for (auto* value : {&shader.roles.normal_x, &shader.roles.normal_y, &shader.roles.metal, &shader.roles.red, &shader.roles.green,
				&shader.roles.blue, &shader.roles.gloss, &shader.roles.occlusion, &shader.roles.luminance})
			{
				*value = reader.resolve(*value);
			}

			shader.last_block = find_last_role_block(function, shader.roles);
			shader.blocks = find_region(function, shader.last_block);
			const auto spans = find_branch_spans(function, shader.blocks, shader.last_block);

			std::vector<std::string> roots;
			for (const auto* value : shader.roles.values())
			{
				roots.emplace_back(*value);
			}

			shader.values = reader.slice(roots);
			for (auto changed = true; changed;)
			{
				changed = false;
				std::set<std::size_t> phi_blocks;
				for (const auto& value : shader.values)
				{
					const auto* entry = function.find(value);
					if (entry->operation == "phi")
					{
						phi_blocks.emplace(entry->block);
					}
				}

				for (const auto& [block, span] : spans)
				{
					if (std::ranges::any_of(phi_blocks, [&](const std::size_t phi) { return span.contains(phi); }) && shader.live_branches.emplace(block).second)
					{
						shader.values.merge(reader.slice(function.blocks[block].instructions.back().operands));
						changed = true;
					}
				}
			}

			for_each_instruction(function, [&](const instruction& entry)
			{
				if (const auto resolved = reader.resolve(entry.result); resolved != entry.result)
				{
					shader.aliases.emplace(entry.result, resolved);
				}
			});
		}

		std::string get_register_name(const instruction& handle)
		{
			constexpr std::array<const char*, 4> prefixes{"t", "u", "cb", "s"};
			return prefixes.at(std::stoul(handle.arguments.at(1))) + handle.arguments.at(3);
		}

		std::optional<unsigned short> parse_index(const std::string_view text)
		{
			unsigned short value{};
			const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc{} && result.ptr == text.data() + text.size() ? std::optional(value) : std::nullopt;
		}

		std::optional<unsigned short> get_texture_id(const material_shader& shader, const instruction& entry)
		{
			const auto handle = shader.handles.find(std::string(entry.argument(1)));
			if (entry.arguments.empty() || handle == shader.handles.end() || !handle->second.starts_with('t'))
			{
				return std::nullopt;
			}

			const auto slot = parse_index(std::string_view(handle->second).substr(1));
			const auto texture = slot ? shader.texture_ids.find(*slot) : shader.texture_ids.end();
			return texture == shader.texture_ids.end() ? std::nullopt : std::optional(texture->second);
		}

		std::optional<unsigned short> get_constant_id(const material_shader& shader, const instruction& entry)
		{
			const auto handle = shader.handles.find(std::string(entry.argument(1)));
			if (!entry.operation.starts_with("cbufferLoadLegacy") || handle == shader.handles.end() || handle->second != "cb3")
			{
				return std::nullopt;
			}

			const auto row = parse_index(entry.argument(2));
			const auto constant = row ? shader.constant_ids.find(*row) : shader.constant_ids.end();
			if (constant == shader.constant_ids.end())
			{
				unsupported(std::format("material constant row {}", entry.argument(2)));
			}

			return constant->second;
		}

		using slot_table = std::vector<std::pair<int, int>>;

		const slot_table layer_textures
		{
			{MATERIAL_TEXTURE_LAYER_COLOR, zonetool::iw9::MATERIAL_TEXTURE_LAYER_COLOR},
			{MATERIAL_TEXTURE_LAYER_NORMAL, zonetool::iw9::MATERIAL_TEXTURE_LAYER_NORMAL},
			{MATERIAL_TEXTURE_LAYER_MASK, zonetool::iw9::MATERIAL_TEXTURE_LAYER_MASK},
			{MATERIAL_TEXTURE_LAYER_TINT_MASK, zonetool::iw9::MATERIAL_TEXTURE_LAYER_TINT_MASK},
			{123, zonetool::iw9::MATERIAL_TEXTURE_LAYER_HEIGHT},
		};

		const slot_table layer_constants
		{
			{MATERIAL_CONSTANT_LAYER_FLAGS, zonetool::iw9::MATERIAL_CONSTANT_LAYER_FLAGS},
			{MATERIAL_CONSTANT_LAYER_TINT, zonetool::iw9::MATERIAL_CONSTANT_LAYER_COLOR},
			{MATERIAL_CONSTANT_LAYER_RANGES, zonetool::iw9::MATERIAL_CONSTANT_LAYER_RANGES},
		};

		std::optional<material_slot> find_layer_slot(const unsigned short index, const slot_table& table)
		{
			for (const auto& [source, target] : table)
			{
				if (index >= source && index < source + 4)
				{
					return material_slot{static_cast<unsigned char>(target + index - source), index};
				}
			}

			return std::nullopt;
		}

		material_slot get_texture_slot(const unsigned short index)
		{
			const auto slot = find_layer_slot(index, layer_textures);
			return slot ? *slot : (unsupported(std::format("material texture {}", index)), material_slot{});
		}

		material_slot get_constant_slot(const unsigned short index)
		{
			const auto slot = find_layer_slot(index, layer_constants);
			return slot ? *slot : (unsupported(std::format("material constant {}", index)), material_slot{});
		}

		void read_material_inputs(material_shader& shader)
		{
			for_each_instruction(*shader.function, [&](const instruction& entry)
			{
				if (entry.is_call("createHandle"))
				{
					shader.handles.emplace(entry.result, get_register_name(entry));
				}
			});

			std::set<material_slot> textures;
			std::set<material_slot> constants;
			for_each_instruction(*shader.function, [&](const instruction& entry)
			{
				const auto used = shader.values.contains(entry.result);
				if (const auto texture = get_texture_id(shader, entry))
				{
					if (!used)
					{
						unsupported(std::format("material texture {} outside the surface inputs", *texture));
					}

					textures.emplace(get_texture_slot(*texture));
				}

				if (const auto constant = get_constant_id(shader, entry))
				{
					constexpr auto lighting_flags = 72;
					if (used)
					{
						constants.emplace(get_constant_slot(*constant));
					}
					else if (*constant != lighting_flags && !find_layer_slot(*constant, layer_constants))
					{
						unsupported(std::format("material constant {} outside the surface inputs", *constant));
					}
				}
			});

			shader.textures.assign(textures.begin(), textures.end());
			shader.constants.assign(constants.begin(), constants.end());
		}

		bool has_srgb_vertex_color(const MaterialVertexShader* shader)
		{
			const auto scale = std::bit_cast<std::array<char, 4>>(0.947867f);
			const auto& program = shader->prog.loadDef;
			const std::string_view code(reinterpret_cast<const char*>(program.program), program.programSize);
			return code.find(std::string_view(scale.data(), scale.size())) != std::string_view::npos;
		}

		std::string make_load(const std::string& result, const std::string_view type, const std::string& buffer, const std::string& address)
		{
			return std::format("  {} = call %dx.types.ResRet.{} @dx.op.bufferLoad.{}(i32 68, %dx.types.Handle {}, i32 {}, i32 undef)\n",
				result, type, type, buffer, address);
		}

		bool is_material_read(const lighting_shader& shader, const instruction& entry)
		{
			return entry.operation.starts_with("bufferLoad.") && entry.argument(1) == shader.material_buffer;
		}

		const instruction* find_offset(const lighting_shader& shader, const instruction& read)
		{
			const auto* offset = find_first(*shader.function, read.argument(2));
			return offset && (offset->operation == "add" || offset->operation == "or") && parse_index(offset->argument(1)) ? offset : nullptr;
		}

		class shader_writer
		{
		public:
			shader_writer(const material_shader& material_, const lighting_shader& lighting_, const std::size_t donor_flags_row_)
				: material(material_), lighting(lighting_), donor_flags_row(donor_flags_row_),
				material_inputs(material_.function->read_signature("Input")), lighting_inputs(lighting_.function->read_signature("Input"))
			{
			}

			std::string write()
			{
				this->fold_constants();
				const auto surface = this->write_material();
				const auto body = this->write_lighting(surface);
				const auto& function = *this->lighting.function;
				return function.header.substr(function.header.find("target datalayout")) + this->write_types() + function.definition + "\n"
					+ body + "}\n\n" + this->write_declarations() + function.footer;
			}

			std::uint32_t flags_offset() const
			{
				return constants_offset + constant_size * static_cast<std::uint32_t>(this->material.constants.size());
			}

			std::uint32_t texture_offset(const std::size_t index) const
			{
				return this->flags_offset() + constant_size + 4 * static_cast<std::uint32_t>(index);
			}

			bool is_expected_read(const std::uint32_t offset) const
			{
				const auto end = this->texture_offset(this->material.textures.size());
				const auto flags = this->flags_offset();
				return offset == flags + 4 || offset == flags + 12
					|| (offset < flags && offset >= constants_offset && (offset - constants_offset) % constant_size == 0)
					|| (offset >= flags + constant_size && offset < end);
			}

		private:
			static constexpr std::uint32_t constants_offset = 24;
			static constexpr std::uint32_t constant_size = 16;

			const material_shader& material;
			const lighting_shader& lighting;
			std::size_t donor_flags_row;
			std::vector<dxil::signature_element> material_inputs;
			std::vector<dxil::signature_element> lighting_inputs;
			dxil::value_map folded;
			std::unordered_map<std::string, std::string> cleared;
			std::map<int, std::string> added_samplers;
			std::set<std::string> operations;
			int temporaries = 0;

			std::string temporary()
			{
				return std::format("%x{}", this->temporaries++);
			}

			std::string material_name(const std::string& name) const
			{
				const auto alias = this->material.aliases.find(name);
				const auto& value = alias == this->material.aliases.end() ? name : alias->second;
				const auto entry = this->folded.find(value);
				return entry != this->folded.end() ? entry->second : value.starts_with('%') ? "%m" + value.substr(1) : value;
			}

			static std::string lighting_name(const std::string& value)
			{
				return "%d" + value.substr(1);
			}

			static std::size_t get_rank(const std::vector<material_slot>& slots, const unsigned short source)
			{
				return static_cast<std::size_t>(std::ranges::find(slots, source, &material_slot::source) - slots.begin());
			}

			static bool is_zero_scene_constant(const std::string& name)
			{
				// luminance mode, unused debug mode, mip biases
				const std::set<std::string> names{"cb7[14].1", "cb7[175].1", "cb2[7].1", "cb2[8].1", "cb2[9].1"};
				return names.contains(name);
			}

			void fold_constants()
			{
				for (const auto& value : this->material.values)
				{
					const auto* entry = this->material.function->find(value);
					const auto* load = entry->operation == "extractvalue" ? find_first(*this->material.function, entry->argument(0)) : nullptr;
					if (!load || !load->operation.starts_with("cbufferLoadLegacy"))
					{
						continue;
					}

					const auto& buffer = this->material.handles.at(load->arguments.at(1));
					if (buffer == "cb3")
					{
						continue;
					}

					const auto name = std::format("{}[{}].{}", buffer, load->argument(2), entry->argument(1));
					if (!is_zero_scene_constant(name))
					{
						unsupported("scene constant " + name);
					}

					this->folded.emplace(value, load->operation.ends_with("f32") ? zero : "0");
				}
			}

			std::string write_constant(const instruction& entry)
			{
				const auto constant = get_constant_id(this->material, entry);
				if (!constant)
				{
					return {};
				}

				const auto type = entry.operation.substr(entry.operation.rfind('.') + 1);
				const auto address = this->temporary();
				this->operations.emplace("bufferLoad." + type);
				return std::format("  {} = add i32 {}, {}\n", address, lighting_name(this->lighting.material_offset),
					constants_offset + constant_size * get_rank(this->material.constants, *constant))
					+ make_load(this->material_name(entry.result), type, lighting_name(this->lighting.material_buffer), address);
			}

			std::string write_srgb_to_linear(const std::string& result, const std::string& value)
			{
				const auto scaled = this->temporary();
				const auto biased = this->temporary();
				const auto logarithm = this->temporary();
				const auto power = this->temporary();
				const auto curve = this->temporary();
				const auto line = this->temporary();
				const auto dark = this->temporary();
				this->operations.emplace("unary.f32");
				return std::format("  {} = fmul fast float {}, 0x3FEE54ED20000000\n", scaled, value)
					+ std::format("  {} = fadd fast float {}, 0x3FAAB12320000000\n", biased, scaled)
					+ std::format("  {} = call float @dx.op.unary.f32(i32 23, float {})\n", logarithm, biased)
					+ std::format("  {} = fmul fast float {}, 0x4003333340000000\n", power, logarithm)
					+ std::format("  {} = call float @dx.op.unary.f32(i32 21, float {})\n", curve, power)
					+ std::format("  {} = fmul fast float {}, 0x3FB3D07220000000\n", line, value)
					+ std::format("  {} = fcmp fast ole float {}, 0x3FA41C8580000000\n", dark, value)
					+ std::format("  {} = select i1 {}, float {}, float {}\n", result, dark, line, curve);
			}

			std::string write_input(const instruction& entry)
			{
				auto name = this->material_inputs.at(std::stoul(entry.arguments.at(1))).name;
				const auto source_component = std::stoul(entry.arguments.at(3));
				auto component = source_component;
				const auto layered = std::ranges::find(this->lighting_inputs, "NORMAL_TRANSFORM1", &dxil::signature_element::name) != this->lighting_inputs.end();
				const auto vertex_color = name == "COLOR0";
				if (name == "WEIGHTS0")
				{
					if (!layered)
					{
						unsupported("the lighting shader has no layer weights");
					}

					name = "COLOR0";
				}
				else if (vertex_color)
				{
					if (layered || !this->material.srgb_vertex_color)
					{
						unsupported("the lighting shader has no vertex color");
					}

					component = (source_component + 1) % 4; // IW9 stores ARGB
				}

				const auto input = std::ranges::find(this->lighting_inputs, name, &dxil::signature_element::name);
				if (input == this->lighting_inputs.end() || component >= input->mask.size())
				{
					unsupported(std::format("the lighting shader has no input {}.{}", name, component));
				}

				const auto convert = vertex_color && source_component != 3;
				const auto result = this->material_name(entry.result);
				const auto loaded = convert ? this->temporary() : result;
				const auto type = entry.body.substr(0, entry.body.find('@'));
				this->operations.emplace(entry.operation);
				const auto load = std::format("  {} = {}@dx.op.{}(i32 4, i32 {}, i32 0, i8 {}, i32 undef)\n", loaded, type, entry.operation,
					input - this->lighting_inputs.begin(), component);
				return convert ? load + this->write_srgb_to_linear(result, loaded) : load;
			}

			std::string get_sampler(const std::string& name)
			{
				const std::map<std::string, int> samplers{{"s0", 7}, {"s3", 8}, {"s11", 9}, {"s14", 10}};
				const auto sampler = samplers.find(name);
				if (sampler == samplers.end())
				{
					unsupported("sampler " + name);
				}

				if (const auto bound = this->lighting.samplers.find(sampler->second); bound != this->lighting.samplers.end())
				{
					return lighting_name(bound->second);
				}

				return this->added_samplers.emplace(sampler->second, std::format("%smp{}", sampler->second)).first->second;
			}

			std::string write_sample(const instruction& entry)
			{
				const auto texture = get_texture_id(this->material, entry);
				const auto biased = entry.is_call("sampleBias.f32");
				if (!texture || (!biased && !entry.is_call("sample.f32")))
				{
					unsupported("resource read " + entry.operation);
				}

				const auto sampler = this->get_sampler(this->material.handles.at(entry.arguments.at(2)));
				const auto address = this->temporary();
				const auto load = this->temporary();
				const auto index = this->temporary();
				const auto handle = this->temporary();
				auto result = std::format("  {} = add i32 {}, {}\n", address, lighting_name(this->lighting.material_offset),
					this->texture_offset(get_rank(this->material.textures, *texture)));
				result += make_load(load, "i32", lighting_name(this->lighting.material_buffer), address);
				result += std::format("  {} = extractvalue %dx.types.ResRet.i32 {}, 0\n", index, load);
				result += std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 0, i32 {}, i32 {}, i1 false)\n",
					handle, this->lighting.texture_range, index);
				result += std::format("  {} = call %dx.types.ResRet.f32 @dx.op.sample.f32(i32 60, %dx.types.Handle {}, %dx.types.Handle {}",
					this->material_name(entry.result), handle, sampler);
				for (std::size_t i = 3; i < 7; i++)
				{
					result += ", float " + this->material_name(entry.arguments.at(i));
				}

				for (std::size_t i = 7; i < 10; i++)
				{
					result += ", i32 " + this->material_name(entry.arguments.at(i));
				}

				this->operations.emplace("sample.f32");
				this->operations.emplace("bufferLoad.i32");
				return result + ", float " + this->material_name(entry.arguments.at(biased ? 11 : 10)) + ")\n";
			}

			std::string write_instruction(const instruction& entry)
			{
				if (entry.operation.starts_with("cbufferLoadLegacy"))
				{
					return this->write_constant(entry);
				}

				if (entry.operation.starts_with("loadInput"))
				{
					return this->write_input(entry);
				}

				if (this->material.handles.contains(std::string(entry.argument(1))) && contains(entry, "%dx.types.Handle"))
				{
					return this->write_sample(entry);
				}

				if (entry.operation == "alloca" || entry.operation == "load")
				{
					unsupported("indexed temporaries");
				}

				if (contains(entry, "@dx.op."))
				{
					this->operations.emplace(entry.operation);
				}

				auto text = dxil::replace_values(entry.body, [&](const std::string& value) { return this->material_name(value); });
				constexpr std::string_view buffer_type = "%dx.types.CBufRet.";
				if (const auto type = text.find(buffer_type); type != std::string::npos)
				{
					text.replace(type, buffer_type.size(), "%dx.types.ResRet.");
				}

				return std::format("  {} = {}\n", this->material_name(entry.result), text);
			}

			std::string write_branch(const std::size_t block)
			{
				if (block == this->material.last_block)
				{
					const auto& roles = this->material.roles;
					const auto scale = roles.metal_scale.empty() ? std::string{}
						: std::format("  %mscale = fmul fast float {}, {}\n", this->material_name(roles.metal), this->material_name(roles.metal_scale));
					return scale + "  br label %dcont\n";
				}

				const auto& branch = this->material.function->blocks[block].instructions.back();
				const auto conditional = branch.targets.size() > 1;
				if (conditional && !this->material.live_branches.contains(block))
				{
					if (branch.operation != "br")
					{
						unsupported("unused switch");
					}

					return std::format("  br i1 true, label %m{}, label %m{}\n", branch.targets.at(0), branch.targets.at(1));
				}

				return "  " + dxil::replace_values(branch.body, [&](const std::string& value) { return this->material_name(value); }) + "\n";
			}

			std::string write_material()
			{
				auto text = std::format("  br label %m{}\n", this->material.function->blocks[this->material.blocks.front()].name);
				for (const auto index : this->material.blocks)
				{
					const auto& block = this->material.function->blocks[index];
					text += std::format("\nm{}:\n", block.name);
					for (const auto& entry : block.instructions)
					{
						if (this->material.values.contains(entry.result) && !this->folded.contains(entry.result) && !this->material.handles.contains(entry.result))
						{
							text += this->write_instruction(entry);
						}
					}

					text += this->write_branch(index);
				}

				return text + "\ndcont:\n";
			}

			std::string get_role_value(std::string material_roles::* role) const
			{
				const auto scaled = role == &material_roles::metal && !this->material.roles.metal_scale.empty();
				return scaled ? "%mscale" : this->material_name(this->material.roles.*role);
			}

			std::string write_lighting_instruction(const instruction& entry, const bool after)
			{
				auto text = dxil::replace_values(entry.body, [&](const std::string& value)
				{
					if (const auto cleared = this->cleared.find(value); cleared != this->cleared.end())
					{
						return cleared->second;
					}

					const auto role = after ? this->lighting.roles.find(value) : this->lighting.roles.end();
					return role == this->lighting.roles.end() ? lighting_name(value) : this->get_role_value(role->second);
				});

				for (const auto& input : entry.inputs)
				{
					if (input.block == this->lighting.function->blocks[this->lighting.block].name)
					{
						const auto label = std::format("%d{} ]", input.block);
						text.replace(text.find(label), label.size(), "%dcont ]");
					}
				}

				const auto donor_flags = constants_offset + constant_size * static_cast<std::uint32_t>(this->donor_flags_row);
				if ((entry.operation == "add" || entry.operation == "or") && entry.argument(0) == this->lighting.material_offset)
				{
					for (const auto component : {4u, 12u})
					{
						if (entry.argument(1) == std::to_string(donor_flags + component))
						{
							text = std::format("add i32 {}, {}", lighting_name(this->lighting.material_offset), this->flags_offset() + component);
						}
					}
				}

				return entry.result.empty() ? std::format("  {}\n", text) : std::format("  {} = {}\n", lighting_name(entry.result), text);
			}

			void clear_lighting_material()
			{
				const auto& function = *this->lighting.function;
				const auto flags = constants_offset + constant_size * static_cast<std::uint32_t>(this->donor_flags_row);
				std::map<std::string, std::string> reads;
				for_each_instruction(function, [&](const instruction& entry)
				{
					if (is_material_read(this->lighting, entry) && std::pair(entry.block, entry.position) < std::pair(this->lighting.block, this->lighting.position))
					{
						const auto* offset = find_offset(this->lighting, entry);
						const auto index = offset ? parse_index(offset->argument(1)) : std::nullopt;
						if (!index || (*index != flags + 4 && *index != flags + 12))
						{
							reads.emplace(entry.result, entry.operation.ends_with("f32") ? "0.000000e+00" : "0");
						}
					}
					else if (entry.operation == "extractvalue")
					{
						if (const auto read = reads.find(entry.operands.front()); read != reads.end())
						{
							this->cleared.emplace(entry.result, read->second);
						}
					}
				});

				for (const auto& [read, value] : reads)
				{
					this->cleared.emplace(read, value);
				}

				if (!this->lighting.coverage.empty())
				{
					this->cleared.emplace(this->lighting.coverage, one);
				}
			}

			std::string write_lighting(const std::string& surface)
			{
				this->clear_lighting_material();

				std::string text;
				const auto& blocks = this->lighting.function->blocks;
				for (std::size_t i = 0; i < blocks.size(); i++)
				{
					text += std::format("{}d{}:\n", i ? "\n" : "", blocks[i].name);
					for (const auto& [index, name] : i ? std::map<int, std::string>{} : this->added_samplers)
					{
						text += std::format("  {} = call %dx.types.Handle @dx.op.createHandle(i32 57, i8 3, i32 {}, i32 {}, i1 false)\n",
							name, this->lighting.sampler_range, index);
					}

					for (const auto& entry : blocks[i].instructions)
					{
						const auto position = std::pair(i, entry.position);
						const auto splice = std::pair(this->lighting.block, this->lighting.position);
						text += position == splice ? surface : std::string{};
						text += this->cleared.contains(entry.result) ? std::string{} : this->write_lighting_instruction(entry, position >= splice);
					}
				}

				return text;
			}

			std::string write_types() const
			{
				std::string text;
				const auto& header = this->lighting.function->header;
				if (header.find("%dx.types.ResRet.i32 = type") == std::string::npos)
				{
					text += "%dx.types.ResRet.i32 = type { i32, i32, i32, i32, i32 }\n";
				}

				if (header.find("%dx.types.ResRet.f32 = type") == std::string::npos)
				{
					text += "%dx.types.ResRet.f32 = type { float, float, float, float, i32 }\n";
				}

				return text;
			}

			static std::string find_line(const std::string& text, const std::string_view begin, const std::string_view part)
			{
				std::istringstream stream(text);
				for (std::string line; std::getline(stream, line);)
				{
					if (line.starts_with(begin) && line.find(part) != std::string::npos)
					{
						return line;
					}
				}

				return {};
			}

			std::string find_attribute(const std::string& text) const
			{
				const auto line = find_line(this->lighting.function->footer, "attributes #", text);
				if (line.empty())
				{
					unsupported("the lighting shader has no attribute " + text);
				}

				return line.substr(11, line.find(' ', 11) - 11);
			}

			std::string write_declaration(const std::string& operation) const
			{
				const auto& footer = this->material.function->footer;
				if (const auto line = find_line(footer, "declare ", std::format("@dx.op.{}(", operation)); !line.empty())
				{
					const auto attribute = line.rfind('#');
					const auto definition = find_line(footer, std::format("attributes {} = ", line.substr(attribute)), "{");
					return line.substr(0, attribute) + this->find_attribute(definition.substr(definition.find("= {"))) + "\n";
				}

				const auto attribute = this->find_attribute("= { nounwind readonly }");
				if (operation == "sample.f32")
				{
					return std::format("declare %dx.types.ResRet.f32 @dx.op.sample.f32(i32, %dx.types.Handle, %dx.types.Handle, float, float, float, float, i32, i32, i32, float) {}\n", attribute);
				}

				if (operation.starts_with("bufferLoad."))
				{
					const auto type = operation.substr(operation.find('.') + 1);
					return std::format("declare %dx.types.ResRet.{} @dx.op.bufferLoad.{}(i32, %dx.types.Handle, i32, i32) {}\n", type, type, attribute);
				}

				unsupported("operation " + operation);
			}

			std::string write_declarations() const
			{
				std::string text;
				for (const auto& operation : this->operations)
				{
					if (this->lighting.function->footer.find(std::format("@dx.op.{}(", operation)) == std::string::npos)
					{
						text += this->write_declaration(operation);
					}
				}

				return text;
			}
		};

		std::string find_handle(const function_text& function, const std::string_view type, const std::int32_t range)
		{
			std::string handle;
			for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.is_call("createHandle") && entry.argument(1) == type && entry.argument(2) == std::to_string(range))
				{
					handle = handle.empty() ? entry.result : handle;
				}
			});

			return handle;
		}

		void find_lighting_resources(lighting_shader& shader)
		{
			constexpr auto texture_2d = 2;
			constexpr auto material_register = 37;
			std::optional<std::int32_t> material_range;
			std::optional<std::int32_t> texture_range;
			std::optional<std::int32_t> sampler_range;
			for (const auto& [binding, range] : dxil::read_bindings(shader.function->footer))
			{
				if (binding.type == dxil::resource_class_srv && binding.space == 1 && binding.lower_bound == material_register)
				{
					material_range = range;
				}
				else if (binding.type == dxil::resource_class_srv && binding.space == 3 && binding.lower_bound == 0 && binding.kind == texture_2d)
				{
					texture_range = range;
				}
				else if (binding.type == dxil::resource_class_sampler && binding.lower_bound == 7)
				{
					sampler_range = range;
				}
			}

			if (!material_range || !texture_range || !sampler_range)
			{
				unsupported("the lighting shader has no material resources");
			}

			shader.texture_range = *texture_range;
			shader.sampler_range = *sampler_range;
			shader.material_buffer = find_handle(*shader.function, "0", *material_range);

			std::map<std::string, int> offsets;
			for_each_instruction(*shader.function, [&](const instruction& entry)
			{
				if (entry.is_call("createHandle") && entry.argument(1) == "3" && parse_index(entry.argument(3)))
				{
					shader.samplers.emplace(*parse_index(entry.argument(3)), entry.result);
				}

				if (const auto* offset = is_material_read(shader, entry) ? find_offset(shader, entry) : nullptr)
				{
					offsets[offset->arguments.front()]++;
				}
			});

			if (offsets.empty())
			{
				unsupported("the lighting shader reads no material");
			}

			shader.material_offset = std::ranges::max_element(offsets, {}, &std::pair<const std::string, int>::second)->first;
		}

		std::size_t find_decal_mask_block(const function_text& function)
		{
			for (const auto& block : function.blocks)
			{
				for (const auto& entry : block.instructions)
				{
					if (entry.operation == "and" && entry.argument(1) == "1023")
					{
						return entry.block;
					}
				}
			}

			unsupported("the lighting shader has no decal loop");
		}

		std::vector<std::string> read_surface_values(const function_text& function, const std::size_t mask_block)
		{
			const auto& block = function.blocks[mask_block];
			for (const auto successor : block.successors)
			{
				if (successor == mask_block + 1)
				{
					continue;
				}

				std::vector<std::string> values;
				for (const auto& entry : function.blocks[successor].instructions)
				{
					const auto input = std::ranges::find(entry.inputs, block.name, &dxil::phi_input::block);
					if (input != entry.inputs.end())
					{
						values.emplace_back(input->value);
					}
				}

				return values;
			}

			return {};
		}

		std::string find_coverage(const function_text& function, const std::size_t mask_block)
		{
			std::string coverage;
			for_each_instruction(function, [&](const instruction& entry)
			{
				const auto has_value = [&](const std::string_view value)
				{
					return std::ranges::contains(entry.inputs, value, &dxil::phi_input::value);
				};

				const auto constant = std::ranges::all_of(entry.inputs, [](const dxil::phi_input& input) { return input.value == zero || input.value == one; });
				if (entry.block > mask_block || !constant || !has_value(zero) || !has_value(one))
				{
					return;
				}

				if (!coverage.empty())
				{
					unsupported("the lighting shader has more than one surface coverage");
				}

				coverage = entry.result;
			});

			return coverage;
		}

		void find_lighting_roles(lighting_shader& shader)
		{
			const auto& function = *shader.function;
			const auto mask_block = find_decal_mask_block(function);
			const auto values = read_surface_values(function, mask_block);
			shader.coverage = find_coverage(function, mask_block);
			const auto count = values.size();
			if (count < 9)
			{
				unsupported("the lighting shader has no surface values");
			}

			const auto cleared = std::ranges::adjacent_find(values, [](const std::string& a, const std::string& b) { return a == zero && b == zero; });
			if (cleared == values.end() || cleared == values.begin())
			{
				unsupported("the lighting shader has no luminance");
			}

			const material_reader reader{function};
			const auto reach = reader.slice({values[count - 8]});
			const instruction* normal = nullptr;
			for_each_instruction(function, [&](const instruction& entry)
			{
				if (entry.block <= mask_block && reach.contains(entry.result) && is_normal_length(function, entry))
				{
					normal = &entry;
				}
			});

			if (!normal)
			{
				unsupported("the lighting shader has no tangent normal");
			}

			shader.roles =
			{
				{normal->arguments.at(1), &material_roles::normal_x},
				{normal->arguments.at(2), &material_roles::normal_y},
				{values[count - 3], &material_roles::red},
				{values[count - 2], &material_roles::green},
				{values[count - 1], &material_roles::blue},
				{values[count - 4], &material_roles::metal},
				{values[count - 6], &material_roles::gloss},
				{values[count - 7], &material_roles::occlusion},
				{*std::prev(cleared), &material_roles::luminance},
			};

			shader.block = normal->block;
			shader.position = 0;
			for (const auto& entry : function.blocks[shader.block].instructions)
			{
				if (entry.operation == "phi" || shader.roles.contains(entry.result))
				{
					shader.position = entry.position + 1;
				}
			}

			const auto found = std::ranges::count_if(shader.roles, [&](const auto& role) { return function.find(role.first) != nullptr; });
			if (found != 9 || shader.position > normal->position)
			{
				unsupported("the lighting shader has a different surface order");
			}
		}
	}

	std::array<const std::string*, 9> material_roles::values() const
	{
		return {&this->normal_x, &this->normal_y, &this->metal, &this->red, &this->green, &this->blue,
			&this->gloss, &this->occlusion, &this->luminance};
	}

	material_shader read_material_shader(const MaterialTechnique* technique)
	{
		const auto& program = technique->pixelShader->prog.loadDef;
		const auto container = dxil::lift_dxbc({reinterpret_cast<const char*>(program.program), program.programSize});

		material_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		shader.srgb_vertex_color = technique->vertexShader && has_srgb_vertex_color(technique->vertexShader);
		const auto count = technique->perPrimArgCount + technique->perObjArgCount + technique->stableArgCount + technique->neverArgCount;
		for (auto i = 0; i < count; i++)
		{
			const auto& argument = technique->args[i];
			if (argument.shader & MTL_SHADER_STAGE_PS && argument.type == MTL_ARG_MATERIAL_TEXTURE)
			{
				shader.texture_ids.emplace(argument.dest, argument.index);
			}
			else if (argument.shader & MTL_SHADER_STAGE_PS && argument.type == MTL_ARG_MATERIAL_CONST)
			{
				shader.constant_ids.emplace(argument.dest, argument.index);
			}
		}

		material_reader reader{*shader.function};
		find_decal_loop(reader);
		shader.roles = find_roles(reader);
		find_values(reader, shader);
		read_material_inputs(shader);
		return shader;
	}

	lighting_shader read_lighting_shader(const std::string_view container)
	{
		lighting_shader shader{};
		shader.function = dxil::parse_function(dxil::disassemble(container));
		find_lighting_resources(shader);
		find_lighting_roles(shader);
		return shader;
	}

	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const std::size_t donor_flags_row)
	{
		shader_writer writer(material, lighting, donor_flags_row);
		auto container = dxil::optimize(writer.write());

		lighting_shader result{};
		result.function = dxil::parse_function(dxil::disassemble(container));
		find_lighting_resources(result);
		for_each_instruction(*result.function, [&](const instruction& entry)
		{
			if (entry.is_call("createHandle") && entry.argument(1) == "0" && entry.argument(2) == std::to_string(result.texture_range) && parse_index(entry.argument(3)))
			{
				unsupported("the lighting shader samples its own material");
			}

			if (!is_material_read(result, entry))
			{
				return;
			}

			const auto* offset = find_offset(result, entry);
			if (!offset || !writer.is_expected_read(static_cast<std::uint32_t>(*parse_index(offset->argument(1)))))
			{
				unsupported("the lighting shader reads its own material at " + (offset ? offset->arguments.at(1) : "0"));
			}
		});

		return container;
	}
}
