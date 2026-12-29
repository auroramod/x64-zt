#include <std_include.hpp>

#include "../../include.hpp"
#include "emit.hpp"
#include "reflection.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		void emit_probe_cell(alys::shader::assembler& a, const probe_temps& temps, const std::uint32_t position_input)
		{
			const auto world = asm_::r(temps.world);
			const auto grid = asm_::r(temps.value);
			const auto row = asm_::r(temps.local);
			const auto cell = asm_::r(temps.cell);
			const auto probes = asm_::t(IW7_SLOT_REFLECTION_PROBES);
			a.add(world.select("xyz"), asm_::v(position_input).select("xyzx"), code_constant(target::CONST_SRC_CODE_EYEOFFSET).select("xyzx"));
			a.ld_structured(grid.select("xyzw"), dxbc::uint_literal(PROBE_GRID_ELEMENT), dxbc::uint_literal(48), probes.select("xyzw"));
			for (auto i = 0u; i < 3; i++)
			{
				a.ld_structured(row.select("xyzw"), dxbc::uint_literal(PROBE_GRID_ELEMENT), dxbc::uint_literal(i * 16), probes.select("xyzw"));
				a.mad(grid.select("xyzw"), world.select(std::array{"xxxx", "yyyy", "zzzz"}[i]), row.select("xyzw"), grid.select("xyzw"));
			}

			a.div(cell.select("xy"), grid.select("xyxx"), grid.select("wwww"));
			a.sqrt(cell.select("z"), grid.select("z"));
			a.mul(cell.select("xyz"), cell.select("xyzx"), asm_::l(32.0f, 24.0f, 48.0f, 0.0f));
			a.round_ni(cell.select("xyz"), cell.select("xyzx"));
			a.ftoi(cell.select("xyz"), cell.select("xyzx"));
			a.imax(cell.select("xyz"), cell.select("xyzx"), dxbc::uint_literals(0, 0, 0, 0));
			a.imin(cell.select("xyz"), cell.select("xyzx"), dxbc::uint_literals(31, 23, 47, 0));
			a.imad(cell.select("x"), cell.select("y"), dxbc::uint_literal(32), cell.select("x"));
			a.imad(cell.select("x"), cell.select("z"), dxbc::uint_literal(768), cell.select("x"));
			a.ishl(cell.select("x"), cell.select("x"), dxbc::uint_literal(3));
			a.ld_structured(cell.select("y"), dxbc::uint_literal(PROBE_GRID_ELEMENT), dxbc::uint_literal(64), probes.select("xxxx"));
		}

		void emit_box_distance(alys::shader::assembler& a, const probe_temps& temps, const char* component)
		{
			const auto state = asm_::r(temps.state);
			const auto axis = asm_::r(temps.axis);
			const auto extra = asm_::r(temps.extra);
			const auto value = asm_::r(temps.value);
			a.dp3(axis.select("w"), asm_::r(temps.direction).select("xyzx"), axis.select("xyzx"));
			a.dp3(value.select("x"), asm_::r(temps.local).select("xyzx"), axis.select("xyzx"));
			a.add(value.select("yz"), extra.select("xxyx"), value.select("xxxx").neg());
			a.lt(value.select("w"), axis.select("w"), asm_::l(0.0f));
			a.movc(value.select("x"), value.select("w"), value.select("y"), value.select("z"));
			a.div(value.select("x"), value.select("x"), axis.select("w"));
			a.max(value.select("x"), value.select("x"), asm_::l(0.0f));
			a.min(state.select(component), state.select(component), value.select("x"));
		}

		void emit_probe_direction(alys::shader::assembler& a, const probe_temps& temps)
		{
			const auto state = asm_::r(temps.state);
			const auto axis = asm_::r(temps.axis);
			const auto extra = asm_::r(temps.extra);
			const auto value = asm_::r(temps.value);
			const auto probe = state.select("y");
			const auto probes = asm_::t(IW7_SLOT_REFLECTION_PROBES);

			a.mov(state.select("w"), asm_::l(1000000.0f));
			for (auto i = 0u; i < 3; i++)
			{
				a.ld_structured(axis.select("xyz"), probe, dxbc::uint_literal(28 + i * 12), probes.select("xyzx"));
				a.ld_structured(extra.select("xy"), probe, dxbc::uint_literal(104 + i * 8), probes.select("xyxx"));
				emit_box_distance(a, temps, "w");
			}

			a.ld_structured(extra.select("xyzw"), probe, dxbc::uint_literal(0), probes.select("xyzw"));
			a.mad(value.select("xyz"), asm_::r(temps.direction).select("xyzx"), state.select("wwww"), asm_::r(temps.world).select("xyzx"));
			a.add(value.select("xyz"), value.select("xyzx"), extra.select("xyzx").neg());
			a.ine(value.select("w"), extra.select("x"), dxbc::uint_literal(0xFFFFFFFF));
			a.movc(value.select("xyz"), value.select("wwww"), value.select("xyzx"), asm_::r(temps.direction).select("xyzx"));

			const auto rotation = asm_::r(temps.local);
			a.ld_structured(rotation.select("xyzw"), probe, dxbc::uint_literal(88), probes.select("xyzw"));
			a.mul(axis.select("xyz"), rotation.select("zxyz"), value.select("yzxy"));
			a.mad(axis.select("xyz"), rotation.select("yzxy"), value.select("zxyz"), axis.select("xyzx").neg());
			a.add(axis.select("xyz"), axis.select("xyzx"), axis.select("xyzx"));
			a.mad(value.select("xyz"), rotation.select("wwww"), axis.select("xyzx"), value.select("xyzx"));
			a.mad(value.select("xyz"), rotation.select("yzxy"), axis.select("zxyz"), value.select("xyzx"));
			a.mad(value.select("xyz"), rotation.select("zxyz").neg(), axis.select("yzxy"), value.select("xyzx"));
			a.utof(value.select("w"), extra.select("w"));
		}

		void emit_probe(alys::shader::assembler& a, const probe_temps& temps)
		{
			const auto state = asm_::r(temps.state);
			const auto local = asm_::r(temps.local);
			const auto axis = asm_::r(temps.axis);
			const auto extra = asm_::r(temps.extra);
			const auto value = asm_::r(temps.value);
			const auto color = asm_::r(temps.color);
			const auto probe = state.select("y");
			const auto probes = asm_::t(IW7_SLOT_REFLECTION_PROBES);

			a.ld_structured(local.select("xyz"), probe, dxbc::uint_literal(16), probes.select("xyzx"));
			a.add(local.select("xyz"), asm_::r(temps.world).select("xyzx"), local.select("xyzx").neg());
			for (auto i = 0u; i < 3; i++)
			{
				a.ld_structured(axis.select("xyz"), probe, dxbc::uint_literal(28 + i * 12), probes.select("xyzx"));
				a.dp3(value.select(std::array{"x", "y", "z"}[i]), local.select("xyzx"), axis.select("xyzx"));
			}

			a.ld_structured(axis.select("xyz"), probe, dxbc::uint_literal(64), probes.select("xyzx"));
			a.ld_structured(extra.select("xyz"), probe, dxbc::uint_literal(76), probes.select("xyzx"));
			a.add(value.select("xyz"), axis.select("xyzx"), value.select("xyzx").abs().neg());
			a.mul(value.select("xyz"), value.select("xyzx"), extra.select("xyzx"));
			a.min(value.select("x"), value.select("x"), value.select("y"));
			a.min_sat(value.select("x"), value.select("x"), value.select("z"));
			a.min(state.select("z"), value.select("x"), state.select("x"));
			a.lt(value.select("x"), asm_::l(0.0f), state.select("z"));
			a.if_nz(value.select("x"));
			{
				emit_probe_direction(a, temps);
				a.set_resource_dimension(asm_::texturecubearray);
				a.set_resource_return_type(asm_::t_float, asm_::t_float, asm_::t_float, asm_::t_float);
				a.sample_l_indexable(value.select("xyz"), value.select("xyzw"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_REFLECTION_PROBE)).select("xyzw"),
					asm_::s(code_sampler(target::TEXTURE_SRC_CODE_REFLECTION_PROBE)), color.select("w"));
				a.ld_structured(axis.select("x"), extra.select("w"), dxbc::uint_literal(0), asm_::t(IW7_SLOT_REFLECTION_PROBE_LUMA).select("xxxx"));
				a.and_(axis.select("x"), axis.select("x"), dxbc::uint_literal(0xFFFF));
				a.f16tof32(axis.select("x"), axis.select("x"));
				a.mul(axis.select("x"), axis.select("x"), asm_::l(0.282095f));
				a.max(axis.select("x"), axis.select("x"), asm_::l(0.0001f));
				a.div(axis.select("x"), state.select("z"), axis.select("x"));
				a.mad(color.select("xyz"), value.select("xyzx"), axis.select("xxxx"), color.select("xyzx"));
				a.add(state.select("x"), state.select("x"), state.select("z").neg());
			}
			a.endif();
		}

		void emit_reflection(alys::shader::assembler& a, const instruction_t& sample, const probe_temps& temps)
		{
			const auto cell = asm_::r(temps.cell);
			const auto state = asm_::r(temps.state);
			const auto value = asm_::r(temps.value);
			const auto color = asm_::r(temps.color);
			a.mov(value.select("xyz"), sample.operands[1]);
			a.dp3(value.select("w"), value.select("xyzx"), value.select("xyzx"));
			a.rsq(value.select("w"), value.select("w"));
			a.mul(asm_::r(temps.direction).select("xyz"), value.select("xyzx"), value.select("wwww"));
			if (sample.opcode.type == D3D10_SB_OPCODE_SAMPLE_L)
			{
				a.mov(color.select("w"), sample.operands[4]);
			}
			else
			{
				a.lod(color.select("w"), asm_::r(temps.direction).select("xyzx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_REFLECTION_PROBE)).select("xyzw"),
					asm_::s(code_sampler(target::TEXTURE_SRC_CODE_REFLECTION_PROBE)));
			}

			a.mov(color.select("xyz"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
			a.mov(state.select("x"), asm_::l(1.0f));
			a.mov(cell.select("z"), dxbc::uint_literal(0));
			a.loop();
			{
				a.ult(value.select("x"), cell.select("y"), cell.select("z"));
				a.breakc_nz(value.select("x"));
				a.ishl(value.select("x"), cell.select("z"), dxbc::uint_literal(2));
				a.iadd(value.select("x"), value.select("x"), cell.select("x"));
				a.ld_raw(cell.select("w"), value.select("x"), asm_::t(IW7_SLOT_REFLECTION_PROBE_MASKS).select("x"));
				a.loop();
				{
					a.ine(value.select("x"), cell.select("w"), dxbc::uint_literal(0));
					a.lt(value.select("y"), asm_::l(0.0f), state.select("x"));
					a.and_(value.select("x"), value.select("x"), value.select("y"));
					a.breakc_z(value.select("x"));
					a.firstbit_lo(state.select("y"), cell.select("w"));
					a.ishl(value.select("x"), dxbc::uint_literal(1), state.select("y"));
					a.xor_(cell.select("w"), cell.select("w"), value.select("x"));
					a.ishl(value.select("x"), cell.select("z"), dxbc::uint_literal(5));
					a.iadd(state.select("y"), state.select("y"), value.select("x"));
					emit_probe(a, temps);
				}
				a.endloop();
				a.iadd(cell.select("z"), cell.select("z"), dxbc::uint_literal(1));
			}
			a.endloop();
			a.mov(sample.operands[0], dxbc::as_temp(sample.operands[2], temps.color));
		}
	}

	void convert_reflections(shader_stage& stage, const std::uint32_t position_input)
	{
		const auto slot = code_slot(target::TEXTURE_SRC_CODE_REFLECTION_PROBE);
		auto& instructions = stage.instructions();
		if (!collect_usage(instructions).textures.contains(slot))
		{
			return;
		}

		const auto first = add_temps(instructions, 9);
		const probe_temps temps{first, first + 1, first + 2, first + 3, first + 4, first + 5, first + 6, first + 7, first + 8};
		stage.add_prologue([&](auto& a)
		{
			emit_probe_cell(a, temps, position_input);
		});

		rewrite(instructions, [&](auto& a, const instruction_t& instruction)
		{
			if (!is_sample(instruction, slot))
			{
				return false;
			}

			if (instruction.opcode.type != D3D10_SB_OPCODE_SAMPLE_L && instruction.opcode.type != D3D10_SB_OPCODE_SAMPLE)
			{
				throw std::runtime_error("reflection sample has an unknown lod");
			}

			emit_reflection(a, instruction, temps);
			return true;
		});
	}
}
