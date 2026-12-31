#include <std_include.hpp>

#include "../../include.hpp"
#include "emit.hpp"
#include "light_loop.hpp"

#include <formats/shaders/light_term.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		auto specular_scale = 2.5f;

		bool needs_derivatives(const instruction_t& instruction)
		{
			switch (instruction.opcode.type)
			{
			case D3D10_SB_OPCODE_SAMPLE:
			case D3D10_SB_OPCODE_SAMPLE_B:
			case D3D10_SB_OPCODE_SAMPLE_C:
			case D3D10_1_SB_OPCODE_LOD:
			case D3D10_SB_OPCODE_DERIV_RTX:
			case D3D10_SB_OPCODE_DERIV_RTY:
			case D3D11_SB_OPCODE_DERIV_RTX_COARSE:
			case D3D11_SB_OPCODE_DERIV_RTX_FINE:
			case D3D11_SB_OPCODE_DERIV_RTY_COARSE:
			case D3D11_SB_OPCODE_DERIV_RTY_FINE:
				return true;
			default:
				return false;
			}
		}

		code_unit get_unit(const instruction_list& instructions, const std::size_t begin)
		{
			const auto type = instructions[begin].opcode.type;
			const auto block = type == D3D10_SB_OPCODE_IF || type == D3D10_SB_OPCODE_LOOP || type == D3D10_SB_OPCODE_SWITCH;
			code_unit unit{begin, block ? find_block_end(instructions, begin) + 1 : begin + 1};
			for (auto i = begin; i < unit.end; i++)
			{
				const auto& instruction = instructions[i];
				for (const auto& operand : instruction.operands)
				{
					if (operand.type != D3D10_SB_OPERAND_TYPE_TEMP)
					{
						continue;
					}

					const auto temp = operand.indices[0].value.uint32;
					if (is_destination(operand))
					{
						unit.writes[temp] |= operand.components.mask;
						continue;
					}

					unit.reads[temp] |= read_components(operand, get_read_mask(instruction, operand), instruction.opcode.type);
				}
			}

			if (block)
			{
				for (const auto& [temp, mask] : unit.writes)
				{
					unit.reads[temp] |= mask;
				}
			}

			return unit;
		}

		bool has_component_results(const instruction_t& instruction)
		{
			const auto writes = std::ranges::count_if(instruction.operands, is_destination);
			return writes == 1 && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP && reads_by_component(instruction);
		}

		operand_t write_temp(const std::uint32_t temp, const std::uint8_t mask)
		{
			operand_t result = asm_::r(temp).select("xyzw").mask();
			result.components.mask = mask;
			return result;
		}

		class loop_body // the code that reads the light, the rest stays outside of the loop
		{
		public:
			loop_body(instruction_list& code, const std::set<std::uint32_t>& inputs)
				: instructions(code), light_inputs(inputs)
			{
			}

			instruction_list split(const std::uint32_t temp_count)
			{
				this->first_temp = add_temps(this->instructions, temp_count);
				this->varying.resize(temp_count);
				this->loaded.resize(temp_count);
				for (const auto input : this->light_inputs)
				{
					this->varying[input] = 0xF;
					this->loaded[input] = 0xF;
				}

				instruction_list result;
				for (auto i = first_code(this->instructions); i < this->instructions.size();)
				{
					i = this->visit(i, result);
				}

				return result;
			}

			std::uint32_t loop_temp(const std::uint32_t temp) const
			{
				return this->first_temp + temp;
			}

			void check_tail(const instruction_list& tail, const std::uint32_t color)
			{
				this->varying[color] &= ~0x7;
				for (std::size_t i = 0; i < tail.size();)
				{
					const auto unit = get_unit(tail, i);
					if (std::ranges::any_of(unit.reads, [&](const auto& entry) { return (this->varying[entry.first] & entry.second) != 0; }))
					{
						throw std::runtime_error("light is read after the color");
					}

					this->clear(unit);
					i = unit.end;
				}
			}

		private:
			instruction_list& instructions;
			const std::set<std::uint32_t>& light_inputs;
			std::vector<std::uint8_t> varying;
			std::vector<std::uint8_t> loaded;
			std::uint32_t first_temp{};

			void clear(const code_unit& unit)
			{
				for (const auto& [temp, mask] : unit.writes)
				{
					if (!this->light_inputs.contains(temp))
					{
						this->varying[temp] &= ~mask;
						this->loaded[temp] &= ~mask;
					}
				}
			}

			std::uint8_t get_varying_mask(const instruction_t& instruction) const
			{
				std::uint8_t result{};
				for (auto i = 0u; i < 4; i++)
				{
					const auto component = static_cast<std::uint8_t>(instruction.operands[0].components.mask & (1u << i));
					const auto is_varying = component && std::ranges::any_of(instruction.operands, [&](const operand_t& operand)
					{
						return operand.type == D3D10_SB_OPERAND_TYPE_TEMP && !is_destination(operand)
							&& (read_components(operand, component, instruction.opcode.type) & this->varying[operand.indices[0].value.uint32]);
					});

					result |= is_varying ? component : 0;
				}

				return result;
			}

			std::size_t visit(const std::size_t begin, instruction_list& result)
			{
				const auto source = get_unit(this->instructions, begin);
				const auto is_varying = std::ranges::any_of(source.reads, [&](const auto& entry)
				{
					return (this->varying[entry.first] & entry.second) != 0;
				});

				if (!is_varying)
				{
					this->clear(source);
					return source.end;
				}

				if (source.writes.empty() && this->instructions[begin].opcode.type == D3D10_SB_OPCODE_DISCARD)
				{
					throw std::runtime_error("light discards the pixel");
				}

				instruction_list code(this->instructions.begin() + begin, this->instructions.begin() + source.end);
				if (has_component_results(code[0]))
				{
					code[0].operands[0].components.mask = this->get_varying_mask(code[0]);
				}

				const auto unit = get_unit(code, 0);
				const auto captures = this->capture_inputs(unit, result);
				for (auto& instruction : code)
				{
					if (needs_derivatives(instruction))
					{
						throw std::runtime_error("light code samples with derivatives");
					}

					for (auto& operand : instruction.operands)
					{
						if (operand.type == D3D10_SB_OPERAND_TYPE_TEMP)
						{
							operand.indices[0].value.uint32 += this->first_temp;
						}
						else if (operand.type == D3D10_SB_OPERAND_TYPE_INDEXABLE_TEMP)
						{
							throw std::runtime_error("light code reads an array");
						}
					}

					result.emplace_back(instruction);
				}

				this->clear(source);
				for (const auto& [temp, mask] : unit.writes)
				{
					this->varying[temp] |= mask;
					this->loaded[temp] |= mask;
				}

				replace_range(this->instructions, begin, begin, captures);
				return source.end + captures.size();
			}

			instruction_list capture_inputs(const code_unit& unit, instruction_list& result)
			{
				instruction_list captures;
				for (const auto& [temp, mask] : unit.reads)
				{
					const auto missing = static_cast<std::uint8_t>(mask & ~this->loaded[temp]);
					if (!missing)
					{
						continue;
					}

					const auto capture = add_temps(this->instructions, 1);
					std::ranges::move(assemble([&](auto& a)
					{
						a.mov(write_temp(capture, missing), asm_::r(temp).select("xyzw").swz());
					}), std::back_inserter(captures));

					std::ranges::move(assemble([&](auto& a)
					{
						a.mov(write_temp(this->loop_temp(temp), missing), asm_::r(capture).select("xyzw").swz());
					}), std::back_inserter(result));

					this->loaded[temp] |= missing;
				}

				return captures;
			}
		};

		void emit_light_range(alys::shader::assembler& a, const light_loop_temps& temps, const std::uint32_t screen_input)
		{
			const auto range = asm_::r(temps.range); // first word index, first light, last word, mask
			const auto word = asm_::r(temps.word); // word, full mask
			const auto value = asm_::r(temps.value);
			const auto params = code_constant(target::CONST_SRC_CODE_FRUSTUM_GRID_LIGHT_PARAMS);
			a.ftou(value.select("xy"), asm_::v(screen_input).select("xyxx"));
			a.ushr(value.select("xy"), value.select("xyxx"), dxbc::uint_literals(3, 3, 0, 0));
			a.add(value.select("z"), code_constant(target::CONST_SRC_CODE_RENDER_TARGET_SIZE).select("x"), asm_::l(7.0f));
			a.mul(value.select("z"), value.select("z"), asm_::l(0.125f));
			a.ftou(value.select("z"), value.select("z"));
			a.imad(value.select("x"), value.select("y"), value.select("z"), value.select("x"));
			a.imad(range.select("x"), value.select("x"), params.select("x"), dxbc::uint_literal(0));

			a.max(value.select("y"), asm_::v(screen_input).select("w"), asm_::l(0.0f));
			a.ftou(value.select("y"), value.select("y"));
			a.ushr(value.select("y"), value.select("y"), dxbc::uint_literal(5));
			a.umin(value.select("y"), value.select("y"), dxbc::uint_literal(8191));
			a.set_resource_dimension(asm_::buffer);
			a.set_resource_return_type(asm_::t_uint, asm_::t_uint, asm_::t_uint, asm_::t_uint);
			a.ld_indexable(value.select("y"), value.select("yyyy"), asm_::t(IW7_SLOT_LIGHT_Z_BINS).select("yxzw"));

			a.ushr(range.select("y"), value.select("y"), dxbc::uint_literal(16));
			a.ushr(word.select("x"), range.select("y"), dxbc::uint_literal(5));
			a.ubfe(value.select("z"), dxbc::uint_literal(11), dxbc::uint_literal(5), value.select("y"));
			a.iadd(value.select("w"), params.select("x"), dxbc::uint_literal(0xFFFFFFFF));
			a.imax(value.select("w"), value.select("w"), dxbc::uint_literal(0));
			a.umin(range.select("z"), value.select("w"), value.select("z"));
			a.and_(value.select("y"), value.select("y"), dxbc::uint_literal(0xFFFF));
			a.iadd(value.select("y"), value.select("y"), range.select("y").neg());
			a.iadd(value.select("y"), value.select("y"), dxbc::uint_literal(1));
			a.imax(value.select("y"), value.select("y"), dxbc::uint_literal(0));
			a.imin(value.select("y"), value.select("y"), dxbc::uint_literal(32));
			a.ieq(word.select("y"), value.select("y"), dxbc::uint_literal(32));
			a.ishl(range.select("w"), dxbc::uint_literal(0xFFFFFFFF), value.select("y"));
			a.not_(range.select("w"), range.select("w"));
		}

		void emit_light_word(alys::shader::assembler& a, const light_loop_temps& temps)
		{
			const auto range = asm_::r(temps.range);
			const auto word = asm_::r(temps.word); // z: lights, w: first light of the word
			const auto value = asm_::r(temps.value);
			a.iadd(value.select("x"), range.select("x"), word.select("x"));
			a.set_resource_dimension(asm_::buffer);
			a.set_resource_return_type(asm_::t_uint, asm_::t_uint, asm_::t_uint, asm_::t_uint);
			a.ld_indexable(word.select("z"), value.select("xxxx"), asm_::t(IW7_SLOT_LIGHT_TILES).select("yzxw"));
			a.ishl(word.select("w"), word.select("x"), dxbc::uint_literal(5));
			a.iadd(value.select("x"), range.select("y"), word.select("w").neg());
			a.imax(value.select("x"), value.select("x"), dxbc::uint_literal(0));
			a.imin(value.select("x"), value.select("x"), dxbc::uint_literal(31));
			a.ishl(value.select("x"), range.select("w"), value.select("x"));
			a.movc(value.select("x"), word.select("y"), dxbc::uint_literal(0xFFFFFFFF), value.select("x"));
			a.and_(word.select("z"), word.select("z"), value.select("x"));
		}

		void emit_attenuation(alys::shader::assembler& a, const light_loop_temps& temps, const pixel_temps& pixel, const std::uint32_t position_input)
		{
			const auto record = asm_::r(temps.record);
			const auto factor = asm_::r(temps.factor); // attenuation, light, cone, spot
			const auto value = asm_::r(temps.value); // cone or 1, falloff, distance / radius, distance
			const auto direction = asm_::r(temps.direction);
			const auto lights = asm_::t(IW7_SLOT_LIGHTS);
			a.ld_structured(record.select("xyzw"), factor.select("y"), dxbc::uint_literal(LIGHT_RECORD_ORIGIN), lights.select("xyzw"));
			a.add(direction.select("xyz"), record.select("xyzx"), asm_::v(position_input).select("xyzx").neg());
			a.dp3(value.select("w"), direction.select("xyzx"), direction.select("xyzx"));
			a.sqrt(value.select("w"), value.select("w"));
			a.div(direction.select("xyz"), direction.select("xyzx"), value.select("wwww"));
			a.mul_sat(value.select("z"), value.select("w"), record.select("w"));

			a.ld_structured(record.select("xyzw"), factor.select("y"), dxbc::uint_literal(LIGHT_RECORD_DIRECTION), lights.select("xyzw"));
			a.ld_structured(value.select("xy"), factor.select("y"), dxbc::uint_literal(LIGHT_RECORD_CONE), lights.select("xyxx"));
			a.dp3(factor.select("z"), record.select("xyzx"), direction.select("xyzx"));
			a.mad_sat(factor.select("z"), factor.select("z"), value.select("x"), value.select("y"));
			a.ubfe(value.select("x"), dxbc::uint_literal(2), dxbc::uint_literal(8), record.select("w"));
			a.ieq(factor.select("w"), value.select("x"), dxbc::uint_literal(LIGHT_RECORD_TYPE_SPOT));
			a.movc(value.select("x"), factor.select("w"), factor.select("z"), asm_::l(1.0f));

			a.and_(value.select("y"), record.select("w"), dxbc::uint_literal(LIGHT_RECORD_DYNAMIC));
			a.if_nz(value.select("y"));
			{
				a.ld_structured(factor.select("x"), factor.select("y"), dxbc::uint_literal(LIGHT_RECORD_BULB_RADIUS), lights.select("xxxx"));
				a.div_sat(factor.select("x"), factor.select("x"), value.select("w"));
				a.mul(factor.select("x"), factor.select("x"), factor.select("x"));
				a.ld_structured(value.select("y"), factor.select("y"), dxbc::uint_literal(LIGHT_RECORD_FALLOFF), lights.select("xxxx"));
				a.add(value.select("z"), value.select("z").neg(), asm_::l(1.0f));
				a.mul_sat(value.select("y"), value.select("y"), value.select("z"));
				a.mul(value.select("x"), value.select("x"), value.select("y"));
				a.mad(value.select("y"), value.select("x"), asm_::l(-2.0f), asm_::l(3.0f)); // smoothstep
				a.mul(value.select("x"), value.select("x"), value.select("x"));
				a.mul(value.select("x"), value.select("x"), value.select("y"));
			}
			a.else_();
			{
				a.mov(factor.select("x"), asm_::l(-2.4957f)); // light_point_linear fit
				for (const auto coefficient : {6.2571f, -5.1194f, 0.3302f, 1.0034f})
				{
					a.mad(factor.select("x"), factor.select("x"), value.select("z"), asm_::l(coefficient));
				}

				a.mov_sat(factor.select("x"), factor.select("x"));
				a.mul(factor.select("x"), factor.select("x"), factor.select("x"));
				a.mul(value.select("x"), value.select("x"), asm_::r(pixel.visibility).select("w"));
			}
			a.endif();
			a.mul(factor.select("x"), factor.select("x"), value.select("x"));
		}

		void emit_color(alys::shader::assembler& a, const light_loop_temps& temps)
		{
			const auto light = asm_::r(temps.factor).select("y");
			const auto color = asm_::r(temps.color).select("xyz");
			const auto scale = asm_::r(temps.value).select("x");
			const auto lights = asm_::t(IW7_SLOT_LIGHTS);
			a.ld_structured(color, light, dxbc::uint_literal(LIGHT_RECORD_COLOR), lights.select("xyzx"));
			a.ld_structured(scale, light, dxbc::uint_literal(LIGHT_RECORD_BULB_RADIUS), lights.select("xxxx"));
			a.mul(scale, scale, scale);
			a.mul(scale, scale, asm_::l(1.0f / 1550.0f)); // iw6_h1 comworld
			a.and_(asm_::r(temps.value).select("y"), asm_::r(temps.record).select("w"), dxbc::uint_literal(LIGHT_RECORD_DYNAMIC));
			a.movc(scale, asm_::r(temps.value).select("y"), asm_::l(1.0f), scale);
			a.mul(color, asm_::r(temps.color).select("xyzx"), asm_::r(temps.value).select("xxxx"));
		}

		void emit_shadow(alys::shader::assembler& a, const light_loop_temps& temps, const std::uint32_t position_input)
		{
			const auto record = asm_::r(temps.record);
			const auto factor = asm_::r(temps.factor);
			const auto value = asm_::r(temps.value);
			const auto row = asm_::r(temps.row);
			const auto position = asm_::r(temps.color);
			const auto shadows = asm_::t(IW7_SLOT_SPOT_SHADOWS);
			const auto index = record.select("x");
			a.and_(index, record.select("w"), dxbc::uint_literal(255));
			a.ine(value.select("x"), index, dxbc::uint_literal(255));
			a.if_nz(value.select("x"));
			{
				a.mov(position.select("xyz"), asm_::v(position_input).select("xyzx"));
				a.mov(position.select("w"), asm_::l(1.0f));
				for (auto i = 0u; i < 4; i++) // u, v, depth, w
				{
					a.ld_structured(row.select("xyzw"), index, dxbc::uint_literal(32 + i * 16), shadows.select("xyzw"));
					a.dp4(value.select(std::array{"x", "y", "z", "w"}[i]), position.select("xyzw"), row.select("xyzw"));
				}

				a.div(value.select("xy"), value.select("xyxx"), value.select("wwww"));
				a.ld_structured(row.select("xyzw"), index, dxbc::uint_literal(16), shadows.select("xyzw"));
				a.mul(value.select("z"), value.select("z"), row.select("w"));
				a.mov(position.select("xy"), value.select("xyxx"));
				a.utof(position.select("z"), index);
				sample_level(a, asm_::texture2darray, value.select("w"), position.select("xyzx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_SPOT_SHADOWMAP_ARRAY)).select("yzwx"),
					asm_::s(code_sampler(target::TEXTURE_SRC_CODE_LINEAR_CLAMP)), asm_::l(0.0f));
				a.add(value.select("z"), value.select("z"), value.select("w").neg());
				a.mul(value.select("z"), value.select("z"), row.select("x"));
				a.mul(value.select("z"), value.select("z"), asm_::l(1.442695f));
				a.exp(value.select("z"), value.select("z"));
				a.mad_sat(value.select("z"), value.select("z"), row.select("y"), row.select("z"));
				a.add(value.select("z"), value.select("z"), asm_::l(-1.0f));
				a.movc(value.select("x"), factor.select("w"), asm_::l(1.0f), factor.select("z"));
				a.mad(value.select("z"), value.select("x"), value.select("z"), asm_::l(1.0f));
				a.mul(factor.select("x"), factor.select("x"), value.select("z"));
			}
			a.endif();
		}

		light_setup find_light_setup(const instruction_list& code, const std::uint32_t diffuse, const std::uint32_t specular)
		{
			std::map<std::uint32_t, std::uint8_t> colors{{diffuse, std::uint8_t{0x7}}, {specular, std::uint8_t{0x7}}};
			light_setup result{};
			for (; result.end < code.size() && has_component_results(code[result.end]); result.end++)
			{
				const auto unit = get_unit(code, result.end);
				const auto reads_colors = std::ranges::all_of(unit.reads, [&](const auto& entry) { return !(entry.second & ~colors[entry.first]); });
				const auto reads_shader = std::ranges::any_of(code[result.end].operands, [](const operand_t& operand)
				{
					return operand.type != D3D10_SB_OPERAND_TYPE_TEMP && operand.type != D3D10_SB_OPERAND_TYPE_IMMEDIATE32;
				});

				if (!reads_colors || reads_shader)
				{
					break;
				}

				for (const auto& [temp, mask] : unit.writes)
				{
					colors[temp] |= mask;
				}
			}

			for (auto i = result.end; i < code.size();)
			{
				const auto unit = get_unit(code, i);
				for (const auto& [temp, mask] : unit.reads)
				{
					if (const auto read = static_cast<std::uint8_t>(mask & colors[temp]))
					{
						result.colors[temp] |= read;
					}
				}

				for (const auto& [temp, mask] : unit.writes)
				{
					colors[temp] &= ~mask;
				}

				i = unit.end;
			}

			return result;
		}

		std::optional<gamma_tail> take_gamma_tail(instruction_list& instructions) // clamp and power of a shader that lights in display space
		{
			for (auto i = first_code(instructions); i + 1 < instructions.size(); i++)
			{
				const auto& color = instructions[i].operands;
				const auto is_clamp = [&](const instruction_t& instruction, const std::uint32_t type, const float limit)
				{
					const auto& operands = instruction.operands;
					return instruction.opcode.type == type && operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP && operands[0].components.mask == 0x7
						&& operands[1].type == D3D10_SB_OPERAND_TYPE_TEMP && operands[1].indices[0].value.uint32 == operands[0].indices[0].value.uint32
						&& operands[0].indices[0].value.uint32 == color[0].indices[0].value.uint32
						&& operands[2].type == D3D10_SB_OPERAND_TYPE_IMMEDIATE32 && operands[2].immediate_values[0].float32 == limit;
				};

				if (is_clamp(instructions[i], D3D10_SB_OPCODE_MAX, 0.0f) && is_clamp(instructions[i + 1], D3D10_SB_OPCODE_MIN, 1.0f))
				{
					gamma_tail result{color[0].indices[0].value.uint32, {instructions.begin() + i, instructions.end()}};
					instructions.erase(instructions.begin() + i, instructions.end());
					return result;
				}
			}

			return {};
		}

		instruction_list make_light_code(shader_stage& stage, const pixel_temps& pixel, const light_loop_temps& temps, const std::optional<gamma_tail>& tail)
		{
			auto& instructions = stage.instructions();
			const std::set<std::uint32_t> inputs{pixel.direction, pixel.diffuse, pixel.specular, pixel.visibility};
			loop_body body(instructions, inputs);
			auto code = body.split(temps.range);
			if (tail)
			{
				body.check_tail(tail->code, tail->color);
			}

			for (auto& instruction : code)
			{
				if (writes_temp(instruction, body.loop_temp(pixel.output), 0xF))
				{
					instruction.operands[0].type = D3D10_SB_OPERAND_TYPE_OUTPUT;
					instruction.operands[0].indices[0].value.uint32 = 0;
				}
			}

			const auto setup = find_light_setup(code, body.loop_temp(pixel.diffuse), body.loop_temp(pixel.specular));
			const auto falloff = asm_::r(temps.factor).select("xxxx");
			instruction_list result = assemble([&](auto& a)
			{
				const auto color = asm_::r(temps.color).select("xyzx");
				if (!setup.end)
				{
					a.mul(asm_::r(temps.color).select("xyz"), color, falloff);
				}

				a.mov(asm_::r(body.loop_temp(pixel.direction)).select("xyz"), asm_::r(temps.direction).select("xyzx"));
				a.mov(asm_::r(body.loop_temp(pixel.visibility)).select("x"), asm_::l(1.0f));
				a.mov(asm_::r(body.loop_temp(pixel.diffuse)).select("xyz"), color);
				a.mul(asm_::r(body.loop_temp(pixel.specular)).select("xyz"), color, get_specular_scale());
			});

			instruction_list prefix;
			if (setup.end)
			{
				prefix = std::move(result);
				prefix.insert(prefix.end(), code.begin(), code.begin() + setup.end);
				code.erase(code.begin(), code.begin() + setup.end);
				std::ranges::move(assemble([&](auto& a)
				{
					a.mov(asm_::r(temps.color).select("xyz"), falloff);
				}), std::back_inserter(prefix));

				result = assemble([&](auto& a)
				{
					for (const auto& [temp, mask] : setup.colors)
					{
						a.mul(write_temp(temp, mask), asm_::r(temp).select("xyzw"), asm_::r(temps.color).select("xxxx"));
					}
				});
			}

			std::ranges::move(code, std::back_inserter(result));
			result = light_term(result, add_temps(instructions, 0), temps.color).extract();
			for (auto& instruction : result)
			{
				if (writes_operand(instruction, D3D10_SB_OPERAND_TYPE_OUTPUT, 0))
				{
					instruction.operands[0] = as_temp(instruction.operands[0], temps.term);
				}
			}

			prefix.insert(prefix.end(), result.begin(), result.end());
			return prefix;
		}
	}

	void set_specular_scale(const float scale)
	{
		specular_scale = scale;
	}

	alys::shader::operand_proxy::with_components get_specular_scale()
	{
		return asm_::l(specular_scale, specular_scale, specular_scale, 0.0f);
	}

	void add_light_loop(shader_stage& stage, const pixel_temps& pixel, const std::uint32_t position_input, const std::uint32_t screen_input)
	{
		auto& instructions = stage.instructions();
		const auto first = add_temps(instructions, 9);
		const light_loop_temps temps{first, first + 1, first + 2, first + 3, first + 4, first + 5, first + 6, first + 7, first + 8};
		const auto output = asm_::r(pixel.output);
		const auto tail = take_gamma_tail(instructions);
		if (tail)
		{
			std::ranges::move(assemble([&](auto& a)
			{
				a.mov(output.select("xyz"), asm_::r(tail->color).select("xyzx"));
				a.ret();
			}), std::back_inserter(instructions));
		}

		const auto light = make_light_code(stage, pixel, temps, tail);

		const auto word = asm_::r(temps.word);
		const auto factor = asm_::r(temps.factor);
		const auto value = asm_::r(temps.value);
		auto code = assemble([&](auto& a)
		{
			emit_light_range(a, temps, screen_input);
			a.loop();
			a.ult(value.select("x"), asm_::r(temps.range).select("z"), word.select("x"));
			a.breakc_nz(value.select("x"));
			emit_light_word(a, temps);
			a.loop();
			a.breakc_z(word.select("z"));
			a.firstbit_lo(value.select("x"), word.select("z"));
			a.ishl(value.select("y"), dxbc::uint_literal(1), value.select("x"));
			a.xor_(word.select("z"), word.select("z"), value.select("y"));
			a.iadd(factor.select("y"), word.select("w"), value.select("x"));
			emit_attenuation(a, temps, pixel, position_input);
			a.lt(value.select("x"), asm_::l(0.0f), factor.select("x"));
			a.if_nz(value.select("x"));
			emit_shadow(a, temps, position_input);
			emit_color(a, temps);
		});

		code.insert(code.end(), light.begin(), light.end());
		std::ranges::move(assemble([&](auto& a)
		{
			a.add(output.select("xyz"), output.select("xyzx"), asm_::r(temps.term).select("xyzx"));
			a.endif();
			a.endloop();
			a.iadd(word.select("x"), word.select("x"), dxbc::uint_literal(1));
			a.endloop();
		}), std::back_inserter(code));

		insert_before_return(stage, code);
		if (tail)
		{
			instructions.pop_back();
			std::ranges::move(assemble([&](auto& a)
			{
				a.mov(asm_::r(tail->color).select("xyz"), output.select("xyzx"));
			}), std::back_inserter(instructions));
			std::ranges::copy(tail->code, std::back_inserter(instructions));
		}
	}
}
