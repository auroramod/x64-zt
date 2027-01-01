#include <std_include.hpp>

#include "surface_shader.hpp"

namespace zonetool::iw8::converter::h1::surface_shader
{
	namespace
	{
		using alys::shader::shader_object;
		using dxbc::instruction_list;
		using dxbc::instruction_t;
		using dxbc::operand_t;
		namespace detail = alys::shader::detail;

		constexpr std::uint32_t saturate_control = 1u << (13 - 11);
		constexpr std::uint32_t all = 15;
		constexpr std::uint32_t rgb = 7;

		operand_t reg(const std::uint32_t index, const std::string& components)
		{
			return detail::create_operand(D3D10_SB_OPERAND_TYPE_TEMP, components, {index});
		}

		operand_t dest(const std::uint32_t index, const std::uint32_t mask, const std::uint32_t type = D3D10_SB_OPERAND_TYPE_TEMP)
		{
			return detail::create_operand(type, mask, {index});
		}

		operand_t literal(const float value)
		{
			return detail::create_literal_operand(value, value, value, value);
		}

		instruction_t make(const std::uint32_t opcode, std::vector<operand_t> operands, const bool saturate = false)
		{
			auto instruction = detail::create_instruction(opcode);
			instruction.opcode.controls |= saturate ? saturate_control : 0;
			instruction.operands = std::move(operands);
			return instruction;
		}

		std::uint32_t& index_of(operand_t& operand)
		{
			return operand.indices[0].value.uint32;
		}

		std::uint32_t index_of(const operand_t& operand)
		{
			return operand.indices[0].value.uint32;
		}

		bool is_literal(const operand_t& operand, const float value)
		{
			return operand.type == D3D10_SB_OPERAND_TYPE_IMMEDIATE32 && std::fabs(operand.immediate_values[0].float32 - value) < 0.00001f;
		}

		bool has_literal(const instruction_t& instruction, const float value)
		{
			return std::ranges::any_of(instruction.operands, [&](const operand_t& operand) { return is_literal(operand, value); });
		}

		bool writes_vector(const instruction_t& instruction)
		{
			return !instruction.operands.empty() && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP
				&& std::popcount(static_cast<std::uint32_t>(instruction.operands[0].components.mask)) == 3;
		}

		std::string written_components(const operand_t& operand)
		{
			std::string result;
			for (auto i = 0; i < 4; i++)
			{
				if (operand.components.mask & (1 << i))
				{
					result += "xyzw"[i];
				}
			}

			result.resize(4, result.back());
			return result;
		}

		operand_t read_written(const operand_t& operand)
		{
			return reg(index_of(operand), written_components(operand));
		}

		template <typename Accept>
		std::size_t find(const instruction_list& code, const std::size_t begin, const std::size_t end, const char* what, Accept&& accept)
		{
			for (auto i = begin; i < std::min(end, code.size()); i++)
			{
				if (!dxbc::is_declaration(code[i]) && accept(code[i]))
				{
					return i;
				}
			}

			throw std::runtime_error(std::format("the surface shader has no {}", what));
		}

		std::size_t find_metalness(const instruction_list& code)
		{
			for (auto i = dxbc::first_code(code); i + 2 < code.size(); i++)
			{
				if (code[i].opcode.type == D3D10_SB_OPCODE_ADD && has_literal(code[i], -0.1f)
					&& code[i + 1].opcode.type == D3D10_SB_OPCODE_MUL && has_literal(code[i + 1], 1.0f / 0.9f))
				{
					return i;
				}
			}

			throw std::runtime_error("the surface shader has no metalness");
		}

		void remove_decals(instruction_list& code) // TODO: convert the decal volumes
		{
			for (auto i = dxbc::first_code(code); i < find_metalness(code); i++)
			{
				const auto opcode = code[i].opcode.type;
				if (opcode != D3D10_SB_OPCODE_IF && opcode != D3D10_SB_OPCODE_LOOP)
				{
					continue;
				}

				const auto end = dxbc::find_block_end(code, i);
				const auto has_loop = std::any_of(code.begin() + i, code.begin() + end, [](const instruction_t& instruction)
				{
					return instruction.opcode.type == D3D10_SB_OPCODE_LOOP;
				});
				if (!has_loop)
				{
					i = end;
					continue;
				}

				const auto rest = opcode == D3D10_SB_OPCODE_IF ? dxbc::get_else_code(code, i, end) : instruction_list{};
				dxbc::replace_range(code, i, end + 1, rest);
				i--;
			}
		}

		operand_t find_occlusion(const instruction_list& code, const std::size_t cut) // the factor of the sun highlight
		{
			const auto scale = find(code, cut, code.size(), "sun highlight", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_MUL && has_literal(instruction, 1.0390625f);
			});

			const auto& highlight = code[scale].operands[0];
			for (auto i = scale - 1; i > cut; i--)
			{
				if (!dxbc::writes_temp(code[i], index_of(highlight), highlight.components.mask))
				{
					continue;
				}

				const auto& operands = code[i].operands;
				if (code[i].opcode.type != D3D10_SB_OPCODE_MUL || operands[2].type != D3D10_SB_OPERAND_TYPE_TEMP)
				{
					break;
				}

				const auto& occlusion = operands[2];
				const auto mask = static_cast<std::uint8_t>(1 << occlusion.components.names[0]);
				if (std::any_of(code.begin() + cut, code.begin() + i, [&](const instruction_t& instruction)
				{
					return dxbc::writes_temp(instruction, index_of(occlusion), mask);
				}))
				{
					break;
				}

				return occlusion;
			}

			throw std::runtime_error("the surface shader has no occlusion");
		}

		void write_outputs(instruction_list& code)
		{
			const auto metalness = find_metalness(code);
			const auto limit = metalness + 24;
			const auto specular = find(code, metalness, limit, "specular color", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_MAD && writes_vector(instruction);
			});
			const auto diffuse = find(code, metalness, specular, "diffuse color", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_MUL && writes_vector(instruction);
			});
			const auto root = find(code, specular, limit, "gloss", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_SQRT;
			});
			const auto gloss = find(code, root, limit, "gloss", [&](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_ADD && has_literal(instruction, 1.0f);
			});
			const auto depth = find(code, specular, limit, "tangent normal", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_MAD && has_literal(instruction, 0.6f) && has_literal(instruction, 1.0f);
			});
			const auto normal = find(code, depth, limit, "tangent normal", [](const instruction_t& instruction)
			{
				return instruction.opcode.type == D3D10_SB_OPCODE_MUL && writes_vector(instruction);
			});
			const auto occlusion = find_occlusion(code, normal);

			const auto output = [](const std::uint32_t index, const std::uint32_t mask, const operand_t& value)
			{
				return make(D3D10_SB_OPCODE_MOV, {dest(index, mask, D3D10_SB_OPERAND_TYPE_OUTPUT), value});
			};
			std::map<std::size_t, instruction_list> outputs;
			outputs[diffuse].push_back(output(0, rgb, read_written(code[diffuse].operands[0])));
			outputs[specular].push_back(output(1, rgb, read_written(code[specular].operands[0])));
			outputs[gloss].push_back(output(2, 4, read_written(code[gloss].operands[0])));
			outputs[normal].push_back(output(2, 3, read_written(code[normal].operands[0])));
			outputs[normal].push_back(output(2, 8, occlusion));

			instruction_list result;
			for (auto i = static_cast<std::size_t>(0); i <= std::max(normal, gloss); i++)
			{
				result.push_back(code[i]);
				if (const auto entry = outputs.find(i); entry != outputs.end())
				{
					result.insert(result.end(), entry->second.begin(), entry->second.end());
				}
			}

			code = std::move(result);
		}

		void remove_mip_bias(instruction_list& code)
		{
			for (auto& instruction : code)
			{
				if (instruction.opcode.type == D3D10_SB_OPCODE_SAMPLE_B && instruction.operands[4].type == D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER)
				{
					instruction.operands[4] = detail::create_literal_operand(0.0f);
				}
			}
		}

		void check_inputs(surface& result, const std::uint32_t texcoord)
		{
			for (const auto& instruction : result.code)
			{
				if (dxbc::is_declaration(instruction))
				{
					continue;
				}

				for (const auto& operand : instruction.operands)
				{
					if (operand.type == D3D10_SB_OPERAND_TYPE_INDEXABLE_TEMP || (operand.type == D3D10_SB_OPERAND_TYPE_INPUT && index_of(operand) != texcoord))
					{
						throw std::runtime_error(std::format("the surface reads the input v{}", index_of(operand)));
					}
				}
			}
		}

		void collect_resources(surface& result)
		{
			const auto usage = dxbc::collect_usage(result.code);
			for (const auto& [slot, rows] : usage.rows)
			{
				if (slot != material_buffer)
				{
					throw std::runtime_error(std::format("the surface reads the engine constant cb{}[{}]", slot, *rows.begin()));
				}

				result.constant_rows = *rows.rbegin() + 1;
			}

			if (!usage.whole_buffers.empty())
			{
				throw std::runtime_error("the surface indexes a constant buffer");
			}

			result.textures = usage.textures;
			for (const auto& instruction : result.code)
			{
				std::optional<std::uint32_t> texture, sampler;
				for (const auto& operand : instruction.operands)
				{
					if (operand.type == D3D10_SB_OPERAND_TYPE_RESOURCE)
					{
						texture = index_of(operand);
					}
					else if (operand.type == D3D10_SB_OPERAND_TYPE_SAMPLER)
					{
						sampler = index_of(operand);
					}
				}

				if (texture && sampler)
				{
					result.sampler_of_texture.emplace(*texture, *sampler);
				}
			}
		}

		std::uint32_t get_temp_count(const instruction_list& code)
		{
			const auto temps = std::ranges::find_if(code, [](const instruction_t& instruction) { return instruction.opcode.type == D3D10_SB_OPCODE_DCL_TEMPS; });
			return temps == code.end() ? 0 : temps->operands[0].custom.u.value;
		}

		std::uint32_t take_slot(std::set<std::uint32_t>& used, const std::uint32_t limit)
		{
			auto slot = 0u;
			while (!used.insert(slot).second)
			{
				slot++;
			}

			if (slot >= limit)
			{
				throw std::runtime_error("the light shader has no free slot");
			}

			return slot;
		}

		void add_linearize(instruction_list& code, const std::uint32_t value, const std::uint32_t mask, const std::uint32_t scratch)
		{
			const auto low = scratch, high = scratch + 1, is_low = scratch + 2;
			code.push_back(make(D3D10_SB_OPCODE_MUL, {dest(low, mask), reg(value, "xyzw"), literal(1.0f / 12.92f)}));
			code.push_back(make(D3D10_SB_OPCODE_MAD, {dest(high, mask), reg(value, "xyzw"), literal(1.0f / 1.055f), literal(0.055f / 1.055f)}));
			code.push_back(make(D3D10_SB_OPCODE_LOG, {dest(high, mask), reg(high, "xyzw")}));
			code.push_back(make(D3D10_SB_OPCODE_MUL, {dest(high, mask), reg(high, "xyzw"), literal(2.4f)}));
			code.push_back(make(D3D10_SB_OPCODE_EXP, {dest(high, mask), reg(high, "xyzw")}));
			code.push_back(make(D3D10_SB_OPCODE_GE, {dest(is_low, mask), literal(0.04045f), reg(value, "xyzw")}));
			code.push_back(make(D3D10_SB_OPCODE_MOVC, {dest(value, mask), reg(is_low, "xyzw"), reg(low, "xyzw"), reg(high, "xyzw")}));
		}

		class joiner
		{
		public:
			joiner(const surface& source, const std::string& light, const light_slots& slots, const std::set<std::uint32_t>& srgb_textures,
				std::set<std::uint32_t> bound_textures, std::set<std::uint32_t> bound_samplers)
				: source_(source), light_(shader_object::parse(light)), slots_(slots), srgb_textures_(srgb_textures),
				used_textures_(std::move(bound_textures)), used_samplers_(std::move(bound_samplers))
			{
			}

			joined run()
			{
				this->read_light();
				this->take_slots();
				this->add_texcoord();
				this->add_surface();
				this->add_decode();
				this->assemble();
				this->result_.bytecode = this->light_.serialize();
				dxbc::check_program(this->result_.bytecode, "joined surface");
				return std::move(this->result_);
			}

		private:
			const surface& source_;
			shader_object light_;
			light_slots slots_;
			const std::set<std::uint32_t>& srgb_textures_;
			std::set<std::uint32_t> used_textures_;
			std::set<std::uint32_t> used_samplers_;
			joined result_;

			std::uint32_t first_temp_ = 0;
			std::uint32_t targets_ = 0;
			std::uint32_t scratch_ = 0;
			std::uint32_t texcoord_ = 0;
			std::optional<std::uint32_t> vertex_color_;
			instruction_list code_;

			std::optional<std::uint32_t> replacement(const std::uint32_t slot) const
			{
				if (slot == this->slots_.color)
				{
					return this->targets_;
				}
				if (slot == this->slots_.specular)
				{
					return this->targets_ + 1;
				}
				if (slot == this->slots_.normal)
				{
					return this->targets_ + 3;
				}
				if (slot == this->slots_.occlusion)
				{
					return this->targets_ + 4;
				}

				return {};
			}

			bool is_replaced(const instruction_t& instruction) const
			{
				return std::ranges::any_of(instruction.operands, [this](const operand_t& operand)
				{
					return operand.type == D3D10_SB_OPERAND_TYPE_RESOURCE && this->replacement(index_of(operand));
				});
			}

			void read_light()
			{
				auto& instructions = this->light_.get_instructions();
				this->first_temp_ = get_temp_count(instructions);
				this->targets_ = this->first_temp_ + this->source_.temps;
				this->scratch_ = this->targets_ + 5;
				this->texcoord_ = this->scratch_ + 3;
				if (dxbc::has_signature_element(this->light_, alys::shader::chunk_isgn, "COLOR", 0))
				{
					this->vertex_color_ = dxbc::find_input(this->light_, "COLOR", 0);
				}

				for (const auto& instruction : instructions)
				{
					if (dxbc::is_declaration(instruction))
					{
						if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER && index_of(instruction.operands[0]) == material_buffer
							&& instruction.operands[0].indices[1].value.uint32 > stock_constant_rows)
						{
							throw std::runtime_error("the light shader has more material constants than expected");
						}
						if (dxbc::is_resource_declaration(instruction) && !this->is_replaced(instruction))
						{
							this->used_textures_.insert(index_of(instruction.operands[0]));
						}
						continue;
					}

					for (const auto& operand : instruction.operands)
					{
						if (operand.type == D3D10_SB_OPERAND_TYPE_SAMPLER && !this->is_replaced(instruction))
						{
							this->used_samplers_.insert(index_of(operand));
						}
					}
				}
			}

			void take_slots()
			{
				for (const auto texture : this->source_.textures)
				{
					this->result_.textures[texture] = take_slot(this->used_textures_, 128);
				}

				for (const auto sampler : this->source_.sampler_of_texture | std::views::values)
				{
					if (!this->result_.samplers.contains(sampler))
					{
						this->result_.samplers[sampler] = take_slot(this->used_samplers_, 16);
					}
				}
			}

			void remap(operand_t& operand) const
			{
				switch (operand.type)
				{
				case D3D10_SB_OPERAND_TYPE_TEMP:
					index_of(operand) += this->first_temp_;
					break;
				case D3D10_SB_OPERAND_TYPE_OUTPUT:
					operand.type = D3D10_SB_OPERAND_TYPE_TEMP;
					index_of(operand) += this->targets_;
					break;
				case D3D10_SB_OPERAND_TYPE_INPUT:
					operand.type = D3D10_SB_OPERAND_TYPE_TEMP;
					index_of(operand) = this->texcoord_;
					break;
				case D3D10_SB_OPERAND_TYPE_RESOURCE:
					index_of(operand) = this->result_.textures.at(index_of(operand));
					break;
				case D3D10_SB_OPERAND_TYPE_SAMPLER:
					index_of(operand) = this->result_.samplers.at(index_of(operand));
					break;
				case D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER:
					operand.indices[1].value.uint32 += stock_constant_rows;
					break;
				default:
					break;
				}
			}

			std::uint32_t get_srgb_mask(const instruction_t& instruction) const
			{
				for (const auto& operand : instruction.operands)
				{
					if (operand.type != D3D10_SB_OPERAND_TYPE_RESOURCE || !this->srgb_textures_.contains(index_of(operand)))
					{
						continue;
					}

					auto mask = 0u;
					for (auto i = 0u; i < 4; i++)
					{
						mask |= operand.components.names[i] != D3D10_SB_4_COMPONENT_W ? instruction.operands[0].components.mask & (1u << i) : 0;
					}

					return mask;
				}

				return 0;
			}

			void read_input(const std::uint32_t mask, const std::uint32_t semantic, const std::string& components)
			{
				const auto slot = dxbc::find_input(this->light_, "TEXCOORD", semantic);
				this->code_.push_back(make(D3D10_SB_OPCODE_MOV, {dest(this->texcoord_, mask), detail::create_operand(D3D10_SB_OPERAND_TYPE_INPUT, components, {slot})}));
			}

			void add_texcoord()
			{
				if (dxbc::has_signature_element(this->light_, alys::shader::chunk_isgn, "TEXCOORD", 0))
				{
					this->read_input(3, 0, "xyxx");
					return;
				}

				this->read_input(1, 1, "wwww"); // models pack the coordinate
				this->read_input(2, 5, "wwww");
			}

			void add_surface()
			{
				for (auto instruction : this->source_.code)
				{
					if (dxbc::is_declaration(instruction))
					{
						continue;
					}

					const auto srgb = get_srgb_mask(instruction);
					for (auto& operand : instruction.operands)
					{
						this->remap(operand);
					}

					this->code_.push_back(instruction);
					if (srgb)
					{
						add_linearize(this->code_, index_of(instruction.operands[0]), srgb, this->scratch_);
					}
				}
			}

			void add_decode()
			{
				const auto color = this->targets_, specular = this->targets_ + 1, packed = this->targets_ + 2, normal = this->targets_ + 3, occlusion = this->targets_ + 4;
				for (const auto target : {color, specular})
				{
					this->code_.push_back(make(D3D10_SB_OPCODE_MAX, {dest(target, rgb), reg(target, "xyzx"), literal(0.0f)}));
					this->code_.push_back(make(D3D10_SB_OPCODE_SQRT, {dest(target, rgb), reg(target, "xyzx")}));
				}

				this->code_.push_back(make(D3D10_SB_OPCODE_MOV, {dest(color, 8), literal(1.0f)}));
				this->code_.push_back(make(D3D10_SB_OPCODE_MUL, {dest(specular, 8), reg(packed, "zzzz"), literal(20.0f / 16.0f)}, true)); // 2^(20 g) to 2^(16 g)
				this->code_.push_back(make(D3D10_SB_OPCODE_MOV, {dest(normal, 3), reg(packed, "yxyy")})); // H1 has the bitangent in x
				this->code_.push_back(make(D3D10_SB_OPCODE_MOV, {dest(normal, 12), literal(1.0f)}));
				this->code_.push_back(make(D3D10_SB_OPCODE_MOV, {dest(occlusion, all), reg(packed, "wwww")}, true));
				this->code_.push_back(make(D3D10_SB_OPCODE_SQRT, {dest(occlusion, all), reg(occlusion, "xyzw")}));
			}

			void add_declarations(instruction_list& out) const
			{
				for (auto instruction : this->source_.code)
				{
					const auto is_slot = instruction.opcode.type == D3D10_SB_OPCODE_DCL_SAMPLER || instruction.opcode.type == D3D10_SB_OPCODE_DCL_RESOURCE;
					if (is_slot)
					{
						this->remap(instruction.operands[0]);
						out.push_back(instruction);
					}
				}
			}

			void replace_reads(instruction_t& instruction) const
			{
				for (auto i = 1u; this->vertex_color_ && i < instruction.operands.size(); i++)
				{
					auto& operand = instruction.operands[i];
					if (operand.type == D3D10_SB_OPERAND_TYPE_INPUT && index_of(operand) == *this->vertex_color_)
					{
						operand = literal(1.0f);
					}
				}

				if (!this->is_replaced(instruction))
				{
					return;
				}

				if (instruction.opcode.type != D3D10_SB_OPCODE_SAMPLE)
				{
					throw std::runtime_error("the light shader reads a material texture without a plain sample");
				}

				auto value = instruction.operands[2];
				value.type = D3D10_SB_OPERAND_TYPE_TEMP;
				index_of(value) = *this->replacement(index_of(value));
				instruction = make(D3D10_SB_OPCODE_MOV, {instruction.operands[0], value});
			}

			void assemble()
			{
				auto& light = this->light_.get_instructions();
				const auto first = dxbc::first_code(light);
				instruction_list out;
				for (auto i = static_cast<std::size_t>(0); i < first; i++)
				{
					auto instruction = light[i];
					const auto opcode = instruction.opcode.type;
					if (opcode == D3D10_SB_OPCODE_DCL_TEMPS || this->is_replaced(instruction)
						|| (opcode == D3D10_SB_OPCODE_DCL_SAMPLER && !this->used_samplers_.contains(index_of(instruction.operands[0])))
						|| (opcode == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER && index_of(instruction.operands[0]) == material_buffer))
					{
						continue;
					}

					const auto is_taken = opcode == D3D10_SB_OPCODE_DCL_SAMPLER && std::ranges::any_of(this->result_.samplers | std::views::values,
						[&](const std::uint32_t slot) { return slot == index_of(instruction.operands[0]); });
					if (!is_taken)
					{
						out.push_back(instruction);
					}
				}

				this->add_declarations(out);
				out.push_back(make(D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER, {detail::create_operand(D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER, "xyzw",
					{material_buffer, stock_constant_rows + this->source_.constant_rows})}));
				operand_t count{};
				count.custom.is_custom = true;
				count.custom.u.value = this->texcoord_ + 1;
				out.push_back(make(D3D10_SB_OPCODE_DCL_TEMPS, {count}));
				out.insert(out.end(), this->code_.begin(), this->code_.end());

				for (auto i = first; i < light.size(); i++)
				{
					auto instruction = light[i];
					this->replace_reads(instruction);
					out.push_back(instruction);
				}

				light = std::move(out);
			}
		};
	}

	surface extract(const std::string& program)
	{
		auto shader = shader_object::parse(program);
		auto code = shader.get_instructions();
		remove_decals(code);
		write_outputs(code);
		remove_mip_bias(code);
		dxbc::remove_dead_code(code);
		dxbc::remove_unused_declarations(code);

		surface result{};
		result.texcoord = dxbc::find_input(shader, "TEXCOORDS", 0);
		result.temps = get_temp_count(code);
		result.code = std::move(code);
		check_inputs(result, result.texcoord);
		collect_resources(result);
		return result;
	}

	joined join(const surface& source, const std::string& light, const light_slots& slots, const std::set<std::uint32_t>& srgb_textures,
		std::set<std::uint32_t> bound_textures, std::set<std::uint32_t> bound_samplers)
	{
		return joiner(source, light, slots, srgb_textures, std::move(bound_textures), std::move(bound_samplers)).run();
	}
}
