#include <std_include.hpp>

#include "../../include.hpp"
#include "effect.hpp"
#include "emit.hpp"
#include "pixel.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		bool reads_frame_blend(shader_stage& stage)
		{
			const auto position = find_register(stage, alys::shader::chunk_isgn, "SV_POSITION", 0);
			return position && std::ranges::any_of(stage.instructions(), [&](const instruction_t& instruction)
			{
				return is_input_declaration(instruction) && instruction.operands[0].indices[0].value.uint32 == *position && (instruction.operands[0].components.mask & 8);
			});
		}

		std::uint32_t remove_input(shader_stage& stage, const std::string& name, const std::uint32_t index)
		{
			const auto temp = add_temps(stage.instructions(), 1);
			if (const auto input = find_register(stage, alys::shader::chunk_isgn, name, index))
			{
				replace_input(stage.instructions(), *input, temp);
			}

			return temp;
		}

		void emit_corner(alys::shader::assembler& a, const std::uint32_t corner) // xy: texture coords, zw: side of the quad
		{
			const auto value = asm_::r(corner);
			a.and_(value.select("x"), asm_::v(0).select("x"), uint_literal(3));
			a.iadd(value.select("y"), value.select("x"), uint_literal(1));
			a.ushr(value.select("xy"), value.select("xyxx"), uint_literal(1));
			a.xor_(value.select("y"), value.select("y"), uint_literal(1));
			a.and_(value.select("y"), value.select("y"), uint_literal(1));
			a.utof(value.select("xy"), value.select("xyxx"));
			a.mad(value.select("zw"), value.select("xxxy"), asm_::l(0.0f, 0.0f, 2.0f, 2.0f), asm_::l(0.0f, 0.0f, -1.0f, -1.0f));
		}

		void emit_frame_offset(alys::shader::assembler& a, const std::uint32_t input, const alys::shader::operand_proxy::with_components& offset) // the shader reads the x of a unit vector
		{
			const auto value = asm_::r(input);
			a.mov(value.select("xy"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
			a.mov(value.select("x"), offset);
			a.mul(value.select("z"), value.select("x"), value.select("x"));
			a.add_sat(value.select("z"), value.select("z").neg(), asm_::l(1.0f));
			a.sqrt(value.select("z"), value.select("z"));
			a.mad(value.select("xyz"), value.select("xyzx"), asm_::l(0.5f, 0.5f, 0.5f, 0.0f), asm_::l(0.5f, 0.5f, 0.5f, 0.0f));
		}
	}

	scene_light_output add_scene_light(shader_stage& vertex)
	{
		scene_light_output light{};
		for (const auto& element : vertex.program.get_signatures()[alys::shader::chunk_osgn])
		{
			light.register_ = std::max(light.register_, element.register_ + 1);
			if (element.name == "TEXCOORD")
			{
				light.index = std::max(light.index, element.semantic_index + 1);
			}
		}

		vertex.program.add_output("TEXCOORD", light.index, "xyz", light.register_, alys::shader::NONE, alys::shader::format_float, "");
		vertex.declare([&](auto& a)
		{
			a.dcl_output(asm_::o(light.register_).select("xyz"));
		});

		const auto first = add_temps(vertex.instructions(), 3);
		vertex.add_prologue([&](auto& a)
		{
			const auto quads = asm_::t(IW7_SLOT_EFFECT_QUADS);
			const auto corner = asm_::r(first);
			const auto address = asm_::r(first + 1);
			const auto value = asm_::r(first + 2);
			emit_corner(a, first);
			a.ushr(address.select("x"), asm_::v(0).select("x"), uint_literal(2));
			a.imad(address.select("xyz"), address.select("xxxx"), uint_literals(120, 120, 120, 0), uint_literals(28, 60, 88, 0));
			a.ld_raw(value.select("z"), address.select("x"), quads.select("xxxx"));
			a.ld_raw(value.select("w"), address.select("y"), quads.select("xxxx"));
			a.ld_raw(value.select("xy"), address.select("z"), quads.select("xyzw"));
			a.mad(value.select("xy"), corner.select("xyxx"), value.select("wwww"), value.select("xyxx"));
			a.mov(asm_::o(light.register_).select("xyz"), value.select("xyzx"));
		});

		return light;
	}

	void convert_scene_light(shader_stage& pixel, const scene_light_output& light)
	{
		const auto input = find_register(pixel, alys::shader::chunk_isgn, "COLOR", 0);
		if (!input)
		{
			throw std::runtime_error("lit effect without a vertex color");
		}

		const auto color = asm_::r(copy_input(pixel, *input));
		const auto value = asm_::r(add_temps(pixel.instructions(), 1));
		pixel.program.add_input("TEXCOORD", light.index, "xyz", light.register_, alys::shader::NONE, alys::shader::format_float, "xyz");
		require_input(pixel, "TEXCOORD", light.index, light.register_, 0x7);
		pixel.add_prologue([&](auto& a)
		{
			const auto coords = asm_::v(light.register_);
			sample_level(a, asm_::texture2d, value.select("xyz"), coords.select("xyxx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_EFFECT_LIGHTMAP_COLOR)).select("xyzw"),
				asm_::s(code_sampler(target::TEXTURE_SRC_CODE_LINEAR_CLAMP)), asm_::l(0.0f));
			a.mad(value.select("xyz"), value.select("xyzx"), asm_::l(0.282095f, 0.282095f, 0.282095f, 0.0f), asm_::l(-1.0f, -1.0f, -1.0f, 0.0f)); // average of the SH
			a.mad(value.select("xyz"), value.select("xyzx"), coords.select("zzzz"), asm_::l(1.0f, 1.0f, 1.0f, 0.0f));
			a.mul(color.select("xyz"), color.select("xyzx"), value.select("xyzx"));
		});
	}

	void convert_quad_inputs(shader_stage& stage)
	{
		auto& code = stage.instructions();
		const auto cloud_color = code_row(target::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR);
		const auto is_fountain = std::ranges::any_of(code, [&](const instruction_t& instruction) { return reads_constant(instruction, cloud_color); });
		const auto blends_frames = reads_frame_blend(stage);
		const auto position = asm_::r(remove_input(stage, "SV_POSITION", 0));
		const auto color_temp = remove_input(stage, "COLOR", 0);
		const auto color = asm_::r(color_temp);
		const auto coords = asm_::r(remove_input(stage, "TEXCOORD", 0));
		const auto normal = remove_input(stage, "NORMAL", 0);
		const auto tangent = remove_input(stage, "TEXCOORD", 1);
		const auto first = add_temps(stage.instructions(), 9);
		if (is_fountain)
		{
			redirect_constant(code, cloud_color, color_temp);
			for (auto i = 0u; i < 4; i++) // the vertices are in world space
			{
				replace_constant(code, code_row(target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0, i), code_row(target::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, i));
				replace_constant(code, code_row(target::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX, i), code_row(target::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, i));
			}
		}

		stage.program.get_signatures()[alys::shader::chunk_isgn].clear();
		stage.program.add_input("SV_VertexID", 0, "x", 0, alys::shader::VERTID, alys::shader::format_uint, "x");
		stage.declare([&](auto& a)
		{
			a.dcl_resource_raw(asm_::t(IW7_SLOT_EFFECT_QUADS));
			a.dcl_input_sgv(asm_::v(0).select("x"), asm_::vertex_id);
		});

		stage.add_prologue([&](auto& a)
		{
			const auto quads = asm_::t(IW7_SLOT_EFFECT_QUADS);
			const auto corner = asm_::r(first);
			const auto address = asm_::r(first + 1);
			const auto second_address = asm_::r(first + 2);
			const auto axis_x = asm_::r(first + 3); // w: frame blend
			const auto axis_y = asm_::r(first + 4);
			const auto rect = asm_::r(first + 5); // xy: offset, zw: size
			const auto value = asm_::r(first + 6);
			const auto side = asm_::r(first + 7);
			const auto up = asm_::r(first + 8);
			emit_corner(a, first);
			a.ushr(address.select("x"), asm_::v(0).select("x"), uint_literal(2));
			a.imad(address.select("xyzw"), address.select("xxxx"), uint_literals(120, 120, 120, 120), uint_literals(0, 16, 32, 48));
			a.iadd(second_address.select("xyzw"), address.select("xxxx"), uint_literals(64, 80, 96, 112));
			a.ld_raw(position.select("xyzw"), address.select("x"), quads.select("xyzw")); // w: angle
			a.ld_raw(axis_x.select("xyzw"), address.select("z"), quads.select("xyzw"));
			a.ld_raw(axis_y.select("xyz"), address.select("w"), quads.select("xyzw"));
			a.ld_raw(rect.select("xyzw"), second_address.select("x"), quads.select("xyzw"));
			a.ld_raw(color.select("xyzw"), second_address.select("z"), quads.select("xyzw"));
			a.sincos(value.select("x"), value.select("y"), position.select("w"));
			a.mul(side.select("xyz"), axis_y.select("xyzx"), value.select("xxxx"));
			a.mad(side.select("xyz"), axis_x.select("xyzx"), value.select("yyyy"), side.select("xyzx"));
			a.mul(up.select("xyz"), axis_y.select("xyzx"), value.select("yyyy"));
			a.mad(up.select("xyz"), axis_x.select("xyzx"), value.select("xxxx"), up.select("xyzx").neg());
			a.ld_raw(value.select("xy"), second_address.select("w"), quads.select("xyzw"));
			a.mul(value.select("xy"), value.select("xyxx"), corner.select("zwzz"));
			a.mad(position.select("xyz"), side.select("xyzx"), value.select("xxxx"), position.select("xyzx"));
			a.mad(position.select("xyz"), up.select("xyzx"), value.select("yyyy"), position.select("xyzx"));
			a.mov(position.select("w"), axis_x.select("w"));
			a.mad(coords.select("xy"), corner.select("xyxx"), rect.select("zwzz"), rect.select("xyxx"));
			if (blends_frames)
			{
				a.ld_raw(value.select("xy"), second_address.select("y"), quads.select("xyzw"));
				emit_frame_offset(a, normal, value.select("x"));
				emit_frame_offset(a, tangent, value.select("y"));
				return;
			}

			const auto half = asm_::l(0.5f, 0.5f, 0.5f, 0.0f);
			a.ld_raw(asm_::r(normal).select("xyz"), address.select("y"), quads.select("xyzw"));
			a.mad(asm_::r(normal).select("xyz"), asm_::r(normal).select("xyzx"), half, half);
			a.lt(value.select("x"), rect.select("z"), asm_::l(0.0f));
			a.movc(value.select("x"), value.select("x"), asm_::l(-0.5f), asm_::l(0.5f));
			a.mad(asm_::r(tangent).select("xyz"), side.select("xyzx"), value.select("xxxx"), half);
		});
	}

	void convert_frame_blend(shader_stage& stage)
	{
		if (!reads_frame_blend(stage))
		{
			return;
		}

		const auto input = *find_register(stage, alys::shader::chunk_isgn, "SV_POSITION", 0);
		const auto blend = asm_::r(copy_input(stage, input)).select("w");
		stage.add_prologue([&](auto& a)
		{
			a.and_(blend, asm_::v(input).select("w"), uint_literal(0xFFFF)); // high half: intensity
			a.f16tof32(blend, blend);
		});
	}

	void convert_scene_depth(shader_stage& stage, const std::uint32_t screen_input)
	{
		auto& instructions = stage.instructions();
		const auto slot = code_slot(target::TEXTURE_SRC_CODE_FLOATZ);
		if (!find_code_row(stage, CONST_SRC_CODE_ZNEAR) || !collect_usage(instructions).textures.contains(slot))
		{
			return;
		}

		const auto depth = asm_::r(add_temps(instructions, 1));
		rewrite(instructions, [&](auto& a, const instruction_t& instruction)
		{
			if (!is_sample(instruction, slot))
			{
				return false;
			}

			a.mov(instruction.operands[0], depth.select("zzzz"));
			return true;
		});

		stage.add_prologue([&](auto& a)
		{
			const auto samples = code_constant(target::CONST_SRC_CODE_MSAA_PARAMS).select("x");
			const auto load = [&](const std::uint32_t texture)
			{
				a.ftou(depth.select("xy"), asm_::v(screen_input).select("xyxx"));
				a.mov(depth.select("zw"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
				a.set_resource_dimension(asm_::texture2d);
				a.set_resource_return_type(asm_::t_float, asm_::t_float, asm_::t_float, asm_::t_float);
				a.ld_indexable(depth.select("z"), depth.select("xyzw"), asm_::t(code_slot(texture)).select("yzxw"));
			};

			a.eq(depth.select("w"), samples, asm_::l(2.0f));
			a.if_nz(depth.select("w"));
			load(target::TEXTURE_SRC_CODE_FLOATZ_HALF);
			a.else_();
			a.eq(depth.select("w"), samples, asm_::l(1.0f));
			a.if_nz(depth.select("w"));
			load(target::TEXTURE_SRC_CODE_FLOATZ);
			a.else_();
			a.mov(depth.select("z"), asm_::l(0.0f));
			a.endif();
			a.endif();
			a.div(depth.select("z"), asm_::l(1.0f), depth.select("z").abs()); // IW6 reads znear / depth
		});
	}
}
