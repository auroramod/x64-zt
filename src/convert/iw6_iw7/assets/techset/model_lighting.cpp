#include <std_include.hpp>

#include "../../include.hpp"
#include "model_lighting.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		void emit_basis(alys::shader::assembler& a, const model_probe_temps& temps)
		{
			const auto direction = asm_::r(temps.direction);
			const auto linear = asm_::r(temps.basis);
			const auto quadratic = asm_::r(temps.basis + 1);
			const auto last = asm_::r(temps.basis + 2);
			a.dp3(direction.select("w"), direction.select("xyzx"), direction.select("xyzx"));
			a.rsq(direction.select("w"), direction.select("w"));
			a.mul(direction.select("xyz"), direction.select("xyzx"), direction.select("wwww"));
			a.mov(direction.select("xy"), direction.select("xyxx").neg());
			a.mov(linear.select("x"), asm_::l(0.2820948f));
			a.mul(linear.select("yzw"), direction.select("xyzx"), asm_::l(0.0f, 0.4886025f, 0.4886025f, 0.4886025f));
			a.mul(quadratic.select("xyw"), direction.select("xyxx"), direction.select("yzxz"));
			a.mul(quadratic.select("z"), direction.select("z"), direction.select("z"));
			a.mad(quadratic.select("z"), quadratic.select("z"), asm_::l(3.0f), asm_::l(-1.0f));
			a.mul(quadratic.select("xyzw"), quadratic.select("xyzw"), asm_::l(1.0925484f, 1.0925484f, 0.3153916f, 1.0925484f));
			a.mul(last.select("xy"), direction.select("xyxx"), direction.select("xyxx"));
			a.add(last.select("x"), last.select("x"), last.select("y").neg());
			a.mul(last.select("x"), last.select("x"), asm_::l(0.5462742f));
		}

		void emit_probe_color(alys::shader::assembler& a, const model_probe_temps& temps)
		{
			const auto address = asm_::r(temps.address);
			for (auto i = 0u; i < 4; i++)
			{
				const auto low = asm_::r(temps.low + i);
				const auto high = asm_::r(temps.high + i);
				a.iadd(address.select("y"), address.select("x"), uint_literal(i * 16));
				a.ld_raw(low.select("xyzw"), address.select("y"), asm_::t(IW7_SLOT_MODEL_PROBES).select("xyzw"));
				a.ushr(high.select("xyzw"), low.select("xyzw"), uint_literals(16, 16, 16, 16));
				a.f16tof32(low.select("xyzw"), low.select("xyzw"));
				a.f16tof32(high.select("xyzw"), high.select("xyzw"));
			}

			const auto color = asm_::r(temps.color);
			for (auto i = 0u; i < 27; i++)
			{
				const auto channel = color.select(alys::shader::component_x + i / 9);
				const auto coefficient = asm_::r((i % 2 ? temps.high : temps.low) + i / 8).select(alys::shader::component_x + i / 2 % 4);
				const auto basis = asm_::r(temps.basis + i % 9 / 4).select(alys::shader::component_x + i % 9 % 4);
				if (i % 9)
				{
					a.mad(channel, coefficient, basis, channel);
				}
				else
				{
					a.mul(channel, coefficient, basis);
				}
			}

			a.max(color.select("xyz"), color.select("xyzx"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
		}

		void convert_probe(shader_stage& stage, const pixel_temps& pixel, const std::uint32_t input, const bool lit)
		{
			auto& instructions = stage.instructions();
			const auto slot = code_slot(target::TEXTURE_SRC_CODE_MODEL_LIGHTING);
			if (!collect_usage(instructions).textures.contains(slot))
			{
				return;
			}

			const auto first = add_temps(instructions, 14);
			const model_probe_temps temps{first, first + 1, first + 2, first + 5, first + 9, first + 13};
			const auto coords = copy_input(stage, input);
			stage.add_prologue([&](auto& a)
			{
				const auto address = asm_::r(temps.address);
				a.round_ne(address.select("x"), asm_::v(input).select("y"));
				a.ftoi(address.select("x"), address.select("x"));
				a.ishl(address.select("x"), address.select("x"), uint_literal(6));
				a.iadd(address.select("y"), address.select("x"), uint_literal(52));
				a.ld_raw(address.select("w"), address.select("y"), asm_::t(IW7_SLOT_MODEL_PROBES).select("x"));
				a.ushr(address.select("w"), address.select("w"), uint_literal(16));
				a.f16tof32(address.select("w"), address.select("w"));
				a.mov(asm_::r(coords).select("xyz"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f)); // the volume coords are the normal
				if (lit)
				{
					emit_sun_visibility(a, pixel, address.select("w"));
				}
				else
				{
					a.mov(asm_::r(pixel.visibility).select("x"), address.select("w"));
				}
			});

			rewrite(instructions, [&](auto& a, const instruction_t& instruction)
			{
				if (!is_sample(instruction, slot))
				{
					return false;
				}

				a.mov(asm_::r(temps.direction).select("xyz"), instruction.operands[1]);
				emit_basis(a, temps);
				emit_probe_color(a, temps);
				const auto& dest = instruction.operands[0];
				for (auto i = 0u; i < 4; i++)
				{
					const auto mask = static_cast<std::uint8_t>(1 << i);
					if (dest.components.mask & mask)
					{
						auto result = dest;
						result.components.mask = mask;
						const auto component = static_cast<std::uint32_t>(std::countr_zero(read_components(instruction.operands[2], mask, instruction.opcode.type)));
						a.mov(result, component == 3 ? asm_::r(pixel.visibility).select("x") : asm_::r(temps.color).select(alys::shader::component_x + component));
					}
				}

				return true;
			});
		}

		void convert_vertex_visibility(shader_stage& stage, const pixel_temps& temps, const vertex_component& component)
		{
			const auto value = asm_::r(copy_input(stage, component.register_)).select(alys::shader::component_x + component.component);
			stage.add_prologue([&](auto& a)
			{
				emit_sun_visibility(a, temps, value);
			});

			auto& instructions = stage.instructions();
			const auto begin = first_code(instructions);
			replace_range(instructions, begin, begin, assemble([&](auto& a)
			{
				a.mov(value, asm_::r(temps.visibility).select("x"));
			}));
		}

		bool reads_input(const instruction_list& instructions, const vertex_component& component)
		{
			return std::ranges::any_of(instructions, [&](const instruction_t& instruction)
			{
				return !is_declaration(instruction) && std::ranges::any_of(instruction.operands, [&](const operand_t& operand)
				{
					return operand.type == D3D10_SB_OPERAND_TYPE_INPUT && operand.indices[0].value.uint32 == component.register_
						&& (read_components(operand, get_read_mask(instruction, operand), instruction.opcode.type) & (1u << component.component));
				});
			});
		}

		void convert_sun_share(shader_stage& stage, const pixel_temps& temps, const vertex_outputs& vertex)
		{
			auto& instructions = stage.instructions();
			auto shares = vertex.sun_shares;
			std::erase_if(shares, [&](const vertex_component& share) { return !reads_input(instructions, share); });
			if (shares.size() != 1)
			{
				throw std::runtime_error("pixel shader has an unknown sun share");
			}

			require_input(stage, "TEXCOORD", vertex.position_index, vertex.position, 0x8);
			const auto share = asm_::r(copy_input(stage, shares[0].register_)).select(alys::shader::component_x + shares[0].component);
			const auto visibility = asm_::r(temps.visibility).select("x");
			stage.add_prologue([&](auto& a)
			{
				emit_sun_visibility(a, temps, asm_::v(vertex.position).select("w"));
				a.mul(visibility, visibility, share);
			});

			const auto begin = first_code(instructions);
			replace_range(instructions, begin, begin, assemble([&](auto& a)
			{
				a.mov_sat(share, asm_::r(temps.direction).select("z"));
				a.mul(share, share, visibility);
			}));
		}
	}

	void remove_lookup_scale(shader_stage& stage)
	{
		if (const auto row = find_code_row(stage, CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE))
		{
			replace_constant(stage.instructions(), *row, float_row(1.0f, 1.0f, 1.0f, 1.0f));
		}
	}

	void convert_model_lighting(shader_stage& stage, const pixel_temps& temps, const vertex_outputs& vertex, const bool lit)
	{
		if (vertex.probe)
		{
			convert_probe(stage, temps, vertex.probe->register_, lit);
		}
		else if (collect_usage(stage.instructions()).textures.contains(code_slot(target::TEXTURE_SRC_CODE_MODEL_LIGHTING)))
		{
			throw std::runtime_error("pixel shader reads the model lighting without a probe");
		}

		if (vertex.sun_visibility && lit)
		{
			convert_vertex_visibility(stage, temps, *vertex.sun_visibility);
		}

		if (!vertex.sun_shares.empty() && lit)
		{
			convert_sun_share(stage, temps, vertex);
		}
	}
}
