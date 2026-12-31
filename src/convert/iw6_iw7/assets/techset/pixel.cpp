#include <std_include.hpp>

#include "../../include.hpp"
#include "effect.hpp"
#include "emit.hpp"
#include "light_loop.hpp"
#include "model_lighting.hpp"
#include "pixel.hpp"
#include "reflection.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		void remove_output(shader_stage& stage, const std::uint32_t type, const std::uint32_t index, const std::string& name, const std::uint32_t semantic_index)
		{
			std::erase_if(stage.instructions(), [&](const instruction_t& instruction)
			{
				if (instruction.operands.empty() || instruction.operands[0].type != type)
				{
					return false;
				}

				return type != D3D10_SB_OPERAND_TYPE_OUTPUT || instruction.operands[0].indices[0].value.uint32 == index;
			});

			std::erase_if(stage.program.get_signatures()[alys::shader::chunk_osgn], [&](const signature_element& element)
			{
				return utils::string::to_lower(element.name) == name && element.semantic_index == semantic_index;
			});
		}

		void remove_msaa_test(shader_stage& stage)
		{
			if (const auto row = find_code_row(stage, CONST_SRC_CODE_MSAA_ALPHA_TEST_OFFSETS_PS))
			{
				replace_constant(stage.instructions(), *row, literal_row{});
			}

			remove_output(stage, D3D10_SB_OPERAND_TYPE_OUTPUT_COVERAGE_MASK, 0, "sv_coverage", 0);
		}

		void add_screen_input(shader_stage& stage, const std::uint32_t input)
		{
			auto& inputs = stage.program.get_signatures()[alys::shader::chunk_isgn];
			const auto has_input = std::ranges::any_of(inputs, [](const signature_element& entry)
			{
				return utils::string::to_lower(entry.name) == "sv_position";
			});

			if (!has_input)
			{
				stage.program.add_input("SV_POSITION", 0, "xyzw", input, alys::shader::POS, alys::shader::format_float, "xyzw");
				std::ranges::stable_sort(inputs, {}, &signature_element::register_);
			}
		}

		void redirect_output(shader_stage& stage, const std::uint32_t output, const std::uint32_t temp)
		{
			for (auto& instruction : stage.instructions())
			{
				if (!is_declaration(instruction) && writes_operand(instruction, D3D10_SB_OPERAND_TYPE_OUTPUT, output))
				{
					instruction.operands[0] = as_temp(instruction.operands[0], temp);
				}
			}
		}

		std::map<std::uint32_t, std::uint32_t> redirect_gamma_fog(shader_stage& stage) // temp of each IW7 color
		{
			std::map<std::uint32_t, std::uint32_t> colors;
			auto& instructions = stage.instructions();
			for (const auto& [source, color] : {std::pair{CONST_SRC_CODE_FOG_COLOR_GAMMA, target::CONST_SRC_CODE_FOG_COLOR}, std::pair{CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA, target::CONST_SRC_CODE_FOG_SUN_COLOR}})
			{
				if (const auto row = find_code_row(stage, source))
				{
					const auto temp = add_temps(instructions, 1);
					redirect_constant(instructions, *row, temp);
					colors.emplace(color, temp);
				}
			}

			return colors;
		}

		void add_gamma_fog(shader_stage& stage, const std::uint32_t output, const alys::shader::operand_proxy& color) // inverse of 0x1405CB7A0
		{
			const auto temps = add_temps(stage.instructions(), 2);
			stage.add_prologue([&](auto& a)
			{
				const auto curve = asm_::r(temps);
				const auto test = asm_::r(temps + 1);
				const auto result = asm_::r(output);
				a.mov_sat(result.select("xyz"), color.select("xyzx"));
				a.lt(test.select("xyz"), asm_::l(0.0031308f, 0.0031308f, 0.0031308f, 0.0f), result.select("xyzx"));
				a.log(curve.select("xyz"), result.select("xyzx"));
				a.mul(curve.select("xyz"), curve.select("xyzx"), asm_::l(0.4166667f, 0.4166667f, 0.4166667f, 0.0f));
				a.exp(curve.select("xyz"), curve.select("xyzx"));
				a.mad(curve.select("xyz"), curve.select("xyzx"), asm_::l(1.055f, 1.055f, 1.055f, 0.0f), asm_::l(-0.055f, -0.055f, -0.055f, 0.0f));
				a.mul(result.select("xyz"), result.select("xyzx"), asm_::l(12.92f, 12.92f, 12.92f, 0.0f));
				a.movc(result.select("xyz"), test.select("xyzx"), curve.select("xyzx"), result.select("xyzx"));
			});
		}

		void convert_outputs(shader_stage& stage, const pixel_options& options, const pixel_temps& temps)
		{
			redirect_output(stage, 0, temps.output);
			auto& instructions = stage.instructions();
			if (options.dual_source)
			{
				const auto alpha = add_temps(instructions, 1);
				redirect_output(stage, 1, alpha);
				insert_before_return(stage, assemble([&](auto& a)
				{
					a.mov(asm_::r(temps.output).select("w"), asm_::r(alpha).select("w"));
				}));
			}
			else if (options.opaque)
			{
				insert_before_return(stage, assemble([&](auto& a)
				{
					a.mov(asm_::r(temps.output).select("w"), asm_::l(options.sky ? 0.0f : 1.0f));
				}));
			}

			remove_output(stage, D3D10_SB_OPERAND_TYPE_OUTPUT, 1, "sv_target", 1);
			if (options.output == pixel_output::premultiplied)
			{
				stage.program.add_output("SV_TARGET", 1, "xyzw", 1, alys::shader::NONE, alys::shader::format_float, "");
				stage.declare([&](auto& a)
				{
					a.dcl_output(asm_::o(1).select("xyzw"));
				});
			}
		}

		void add_sun_mask(shader_stage& stage, const pixel_temps& temps, const std::uint32_t screen_input)
		{
			stage.add_prologue([&](auto& a)
			{
				const auto coord = asm_::r(temps.coord);
				const auto direction = asm_::r(temps.direction);
				const auto point = asm_::s(code_sampler(target::TEXTURE_SRC_CODE_POINT_CLAMP));
				const auto color = code_constant(target::CONST_SRC_CODE_SUN_LIGHT_COLOR_AND_UV).select("xyzx");
				a.mul(coord.select("xy"), asm_::v(screen_input).select("xyxx"), code_constant(target::CONST_SRC_CODE_RENDER_TARGET_SIZE).select("zwzz"));
				sample_level(a, asm_::texture2d, asm_::r(temps.mask).select("w"), coord.select("xyxx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_SUN_VISIBILITY)).select("yzwx"), point, asm_::l(0.0f));
				sample_level(a, asm_::texture2d, asm_::r(temps.visibility).select("z"), coord.select("xyxx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_SUN_TRANSMITTANCE)).select("yzxw"), point, asm_::l(0.0f));
				a.mov(direction.select("xyz"), code_constant(target::CONST_SRC_CODE_SUN_LIGHT_DIR).select("xyzx"));
				a.mul(asm_::r(temps.diffuse).select("xyz"), color, asm_::r(temps.visibility).select("zzzz"));
				a.mul(asm_::r(temps.specular).select("xyz"), asm_::r(temps.diffuse).select("xyzx"), get_specular_scale());
				a.mov(asm_::r(temps.visibility).select("w"), asm_::l(1.0f));
			});
		}

		void convert_sun(shader_stage& stage, const pixel_temps& temps, const vertex_outputs& vertex, const std::uint32_t screen_input)
		{
			auto& instructions = stage.instructions();
			add_sun_mask(stage, temps, screen_input);
			redirect_constant(instructions, code_row(target::CONST_SRC_CODE_LIGHT_POSITION), temps.direction);
			redirect_constant(instructions, code_row(target::CONST_SRC_CODE_LIGHT_DIFFUSE), temps.diffuse);
			redirect_constant(instructions, code_row(target::CONST_SRC_CODE_LIGHT_SPECULAR), temps.specular);

			const auto mask = asm_::r(temps.mask).select("w");
			auto baked = vertex.probe || vertex.sun_visibility || !vertex.sun_shares.empty();
			rewrite(instructions, [&](auto& a, const instruction_t& instruction)
			{
				if (!is_sample(instruction, IW7_SLOT_LIGHTMAP_PRIMARY))
				{
					return false;
				}

				baked = true;
				const auto value = asm_::r(temps.value);
				auto sample = instruction;
				sample.operands[0] = value.select("xy").mask();
				sample.operands[2] = asm_::t(IW7_SLOT_LIGHTMAP_PRIMARY).select("xyzw").swz();
				a(sample);
				a.mov(asm_::r(temps.visibility).select("w"), value.select("y"));
				emit_sun_visibility(a, temps, value.select("x"));
				a.mov(instruction.operands[0], asm_::r(temps.visibility).select("xxxx"));
				return true;
			});

			if (!baked)
			{
				stage.add_prologue([&](auto& a)
				{
					const auto shadow = asm_::r(temps.value);
					a.mov_sat(shadow.select("x"), mask.abs());
					a.mul(asm_::r(temps.diffuse).select("xyz"), asm_::r(temps.diffuse).select("xyzx"), shadow.select("xxxx"));
					a.mul(asm_::r(temps.specular).select("xyz"), asm_::r(temps.specular).select("xyzx"), shadow.select("xxxx"));
				});
			}
		}

		void add_fog(shader_stage& stage, const pixel_temps& temps, const std::uint32_t position_input) // share of the fog color, transmittance
		{
			stage.add_prologue([&](auto& a)
			{
				const auto view = asm_::r(temps.coord);
				const auto fog = asm_::r(temps.fog);
				const auto amount = asm_::r(temps.value);
				const auto density = code_constant(target::CONST_SRC_CODE_FOG);
				const auto sun = code_constant(target::CONST_SRC_CODE_FOG_SUN_CONSTS);
				const auto color = code_constant(target::CONST_SRC_CODE_FOG_COLOR);
				const auto position = asm_::v(position_input).select("xyzx");
				a.dp3(view.select("w"), position, position);
				a.sqrt(view.select("w"), view.select("w"));
				a.div(view.select("xyz"), position, view.select("wwww"));
				a.dp3(amount.select("z"), code_constant(target::CONST_SRC_CODE_FOG_SUN_DIR).select("xyzx"), view.select("xyzx"));
				a.add(amount.select("z"), amount.select("z"), sun.select("y").neg());
				a.mul_sat(amount.select("z"), amount.select("z"), sun.select("z"));
				a.add(fog.select("xyz"), color.select("xyzx").neg(), code_constant(target::CONST_SRC_CODE_FOG_SUN_COLOR).select("xyzx"));
				a.mad(fog.select("xyz"), amount.select("zzzz"), fog.select("xyzx"), color.select("xyzx"));
				a.mad(amount.select("xy"), view.select("wwww"), sun.select("wxww"), density.select("wwww"));
				a.mul(amount.select("xy"), amount.select("xyxx"), asm_::l(1.442695f, 1.442695f, 0.0f, 0.0f));
				a.exp(amount.select("xy"), amount.select("xyxx"));
				a.max(amount.select("xy"), amount.select("xyxx"), density.select("yyyy"));
				a.add(amount.select("y"), amount.select("x").neg(), amount.select("y"));
				a.mad_sat(fog.select("w"), amount.select("z"), amount.select("y"), amount.select("x"));
			});
		}

		void convert_vertex_fog(shader_stage& stage, const pixel_temps& temps, const vertex_component& component)
		{
			redirect_constant(stage.instructions(), code_row(target::CONST_SRC_CODE_FOG_COLOR), temps.fog);
			const auto copy = copy_input(stage, component.register_);
			stage.add_prologue([&](auto& a)
			{
				a.mov(asm_::r(copy).select(alys::shader::component_x + component.component), asm_::r(temps.fog).select("w"));
			});
		}

		void emit_volumetrics(alys::shader::assembler& a, const pixel_temps& temps, const bool sky, const std::uint32_t screen_input) // value.xyz: scatter, w: extinction
		{
			const auto depth = asm_::r(temps.coord);
			const auto value = asm_::r(temps.value);
			const auto volume = code_constant(target::CONST_SRC_CODE_VOLUMETRIC_DEPTH);
			const auto sampler = asm_::s(code_sampler(target::TEXTURE_SRC_CODE_LINEAR_CLAMP));
			if (sky)
			{
				a.mad(depth.select("x"), code_constant(target::CONST_SRC_CODE_ZPLANES).select("z"), asm_::l(100000000.0f), asm_::l(-4.0f));
			}
			else
			{
				a.add(depth.select("x"), asm_::v(screen_input).select("w"), asm_::l(-4.0f));
			}

			a.add(depth.select("y"), depth.select("x"), volume.select("x").neg());
			a.add(depth.select("z"), depth.select("y"), volume.select("y").neg());
			a.add(depth.select("w"), depth.select("z"), volume.select("z").neg());
			a.mul_sat(depth.select("xyzw"), depth.select("xyzw"), code_constant(target::CONST_SRC_CODE_VOLUMETRIC_DEPTH_RCP).select("xyzw"));
			a.dp4(depth.select("z"), depth.select("xyzw"), asm_::l(0.25f, 0.25f, 0.25f, 0.25f));
			a.mul(depth.select("xy"), asm_::v(screen_input).select("xyxx"), code_constant(target::CONST_SRC_CODE_RENDER_TARGET_SIZE).select("zwzz"));
			sample_level(a, asm_::texture3d, value.select("w"), depth.select("xyzx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_VOLUMETRIC_EXTINCTION)).select("yzwx"), sampler, asm_::l(0.0f));
			sample_level(a, asm_::texture3d, value.select("xyz"), depth.select("xyzx"), asm_::t(code_slot(target::TEXTURE_SRC_CODE_VOLUMETRIC_SCATTER)).select("xyzw"), sampler, asm_::l(0.0f));
		}

		void emit_fog(alys::shader::assembler& a, const pixel_temps& temps, const pixel_options& options, const std::uint32_t screen_input)
		{
			const auto output = asm_::r(temps.output);
			const auto fog = asm_::r(temps.fog);
			const auto value = asm_::r(temps.value);
			emit_volumetrics(a, temps, options.sky, screen_input);
			if (options.vertex && !options.vertex->fog)
			{
				const auto far_share = asm_::r(temps.coord);
				a.add(far_share.select("w"), fog.select("w").neg(), asm_::l(1.0f));
				a.mul(far_share.select("xyz"), fog.select("xyzx"), far_share.select("wwww"));
				a.mad(value.select("xyz"), far_share.select("xyzx"), value.select("wwww"), value.select("xyzx"));
				a.mul(value.select("w"), value.select("w"), fog.select("w"));
			}

			switch (options.blend)
			{
			case blend_kind::premultiplied:
				a.mul(value.select("xyz"), value.select("xyzx"), output.select("wwww"));
				break;
			case blend_kind::additive:
				a.mov(value.select("xyz"), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
				break;
			case blend_kind::multiply:
				a.add(value.select("xyz"), value.select("wwww").neg(), asm_::l(1.0f, 1.0f, 1.0f, 0.0f));
				break;
			case blend_kind::multiply_double:
				a.mad(value.select("xyz"), value.select("wwww"), asm_::l(-0.5f, -0.5f, -0.5f, 0.0f), asm_::l(0.5f, 0.5f, 0.5f, 0.0f));
				break;
			default:
				break;
			}

			a.mad(output.select("xyz"), output.select("xyzx"), value.select("wwww"), value.select("xyzx"));
		}

		void emit_output(alys::shader::assembler& a, const pixel_temps& temps, const pixel_options& options, const std::uint32_t screen_input)
		{
			const auto output = asm_::r(temps.output);
			if (options.fogged)
			{
				emit_fog(a, temps, options, screen_input);
			}

			const auto is_premultiplied = options.output == pixel_output::premultiplied;
			if (options.output == pixel_output::additive_by_alpha || (is_premultiplied && options.blend != blend_kind::premultiplied))
			{
				a.mul(output.select("xyz"), output.select("xyzx"), output.select("wwww"));
			}

			if (is_premultiplied)
			{
				a.mov(asm_::o(1).select("xyzw"), output.select("wwww"));
			}
			else if (options.output != pixel_output::scene)
			{
				a.mov(output.select("w"), asm_::l(0.0f));
			}

			a.min(asm_::o(0).select("xyz"), output.select("xyzx"), asm_::l(32255.0f, 32255.0f, 32255.0f, 0.0f));
			a.mov(asm_::o(0).select("w"), output.select("w"));
		}

		void declare_resources(shader_stage& stage)
		{
			auto& instructions = stage.instructions();
			instruction_list code = stage.prologue;
			code.insert(code.end(), instructions.begin(), instructions.end());
			const auto textures = collect_usage(code).textures;
			const auto declare = [&](const std::uint32_t slot, auto&& emit)
			{
				if (textures.contains(slot))
				{
					std::erase_if(instructions, [&](const instruction_t& instruction)
					{
						return is_declaration(instruction) && !instruction.operands.empty() && is_resource(instruction.operands[0], slot);
					});

					stage.declare(emit);
				}
			};

			const auto declare_texture = [&](const std::uint32_t slot, const auto dimension)
			{
				declare(slot, [&](auto& a) { a.dcl_resource(asm_::t(slot), dimension, float4_type); });
			};

			const auto declare_buffer = [&](const std::uint32_t slot, const std::uint32_t stride)
			{
				declare(slot, [&](auto& a) { a.dcl_resource_structured(asm_::t(slot), stride); });
			};

			declare_texture(code_slot(target::TEXTURE_SRC_CODE_REFLECTION_PROBE), asm_::texturecubearray);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_SPOT_SHADOWMAP_ARRAY), asm_::texture2darray);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_SUN_VISIBILITY), asm_::texture2d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_SUN_TRANSMITTANCE), asm_::texture2d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_EFFECT_LIGHTMAP_COLOR), asm_::texture2d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_FLOATZ), asm_::texture2d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_FLOATZ_HALF), asm_::texture2d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_VOLUMETRIC_SCATTER), asm_::texture3d);
			declare_texture(code_slot(target::TEXTURE_SRC_CODE_VOLUMETRIC_EXTINCTION), asm_::texture3d);
			declare(IW7_SLOT_MODEL_PROBES, [&](auto& a) { a.dcl_resource_raw(asm_::t(IW7_SLOT_MODEL_PROBES)); });
			declare_buffer(IW7_SLOT_LIGHTS, 88);
			declare_buffer(IW7_SLOT_SPOT_SHADOWS, 96);
			declare_buffer(IW7_SLOT_REFLECTION_PROBES, 128);
			declare_buffer(IW7_SLOT_REFLECTION_PROBE_LUMA, 32);
			declare(IW7_SLOT_REFLECTION_PROBE_MASKS, [&](auto& a) { a.dcl_resource_raw(asm_::t(IW7_SLOT_REFLECTION_PROBE_MASKS)); });
			for (const auto slot : {IW7_SLOT_LIGHT_TILES, IW7_SLOT_LIGHT_Z_BINS})
			{
				declare(slot, [&](auto& a) { a.dcl_resource(asm_::t(slot), asm_::buffer, uint4_type); });
			}
		}

		bool reads_light(shader_stage& stage)
		{
			const auto usage = collect_usage(stage.instructions());
			const auto rows = usage.rows.find(STABLE_BUFFER);
			return rows != usage.rows.end() && rows->second.contains(code_row(target::CONST_SRC_CODE_LIGHT_DIFFUSE).row);
		}

		void convert_shading(shader_stage& stage, const vertex_outputs& vertex, const pixel_temps& temps, const std::uint32_t screen_input, const bool fogged)
		{
			stage.program.add_input("TEXCOORD", vertex.position_index, vertex.sun_shares.empty() ? "xyz" : "xyzw", vertex.position, alys::shader::NONE, alys::shader::format_float, "xyz");
			require_input(stage, "TEXCOORD", vertex.position_index, vertex.position, 0x7);
			if (fogged)
			{
				add_fog(stage, temps, vertex.position);
			}

			if (vertex.fog)
			{
				convert_vertex_fog(stage, temps, *vertex.fog);
			}

			const auto lit = reads_light(stage);
			if (lit)
			{
				convert_sun(stage, temps, vertex, screen_input);
			}

			convert_model_lighting(stage, temps, vertex, lit);

			convert_reflections(stage, vertex.position);
			if (lit)
			{
				add_light_loop(stage, temps, vertex.position, screen_input);
			}
		}
	}

	void require_input(shader_stage& stage, const std::string& name, const std::uint32_t index, const std::uint32_t input, const std::uint8_t mask)
	{
		const auto declaration = std::ranges::find_if(stage.instructions(), [&](const instruction_t& instruction)
		{
			return is_input_ps_declaration(instruction) && instruction.operands[0].indices[0].value.uint32 == input;
		});

		const auto is_position = utils::string::to_lower(name) == "sv_position";
		if (declaration != stage.instructions().end())
		{
			declaration->operands[0].components.mask |= mask;
		}
		else
		{
			stage.declare([&](auto& a)
			{
				operand_t operand = asm_::v(input).select("xyzw").mask();
				operand.components.mask = mask;
				if (is_position)
				{
					a.dcl_input_ps_siv(operand, asm_::position, asm_::linear_noperspective);
				}
				else
				{
					a.dcl_input_ps(operand, asm_::linear);
				}
			});
		}

		find_signature_element(stage.program, alys::shader::chunk_isgn, [&](const signature_element& entry)
		{
			return entry.name == name && entry.semantic_index == index;
		}, name.data()).rw_mask |= mask;
	}

	void emit_sun_visibility(alys::shader::assembler& a, const pixel_temps& temps, const alys::shader::operand_proxy::with_components& baked)
	{
		const auto value = asm_::r(temps.value);
		const auto mask = asm_::r(temps.mask).select("w");
		a.min(value.select("x"), baked, mask.abs());
		a.lt(value.select("y"), mask, asm_::l(0.0f));
		a.movc(asm_::r(temps.visibility).select("x"), value.select("y"), mask.abs(), value.select("x"));
	}

	bool has_discard(shader_stage& stage)
	{
		return std::ranges::any_of(stage.instructions(), [](const instruction_t& instruction)
		{
			return instruction.opcode.type == D3D10_SB_OPCODE_DISCARD;
		});
	}

	void convert_pixel(shader_stage& stage, const pixel_options& options)
	{
		auto& instructions = stage.instructions();
		remove_msaa_test(stage);
		remove_lookup_scale(stage);
		const auto gamma_fog = redirect_gamma_fog(stage);
		bind_constants(stage);
		bind_resources(stage);
		fold_constants(instructions);

		const auto first = add_temps(instructions, 9);
		const pixel_temps temps{first, first + 1, first + 2, first + 3, first + 4, first + 5, first + 6, first + 7, first + 8};
		add_screen_input(stage, options.screen_input);
		const auto screen = find_screen_position(stage, alys::shader::chunk_isgn);
		require_input(stage, screen.name, screen.semantic_index, screen.register_, 0xF);
		convert_outputs(stage, options, temps);
		convert_scene_depth(stage, screen.register_);
		if (options.vertex)
		{
			convert_shading(stage, *options.vertex, temps, screen.register_, options.fogged);
		}

		for (const auto& [color, temp] : gamma_fog)
		{
			const auto has_vertex_fog = options.vertex && options.vertex->fog && color == target::CONST_SRC_CODE_FOG_COLOR;
			add_gamma_fog(stage, temp, has_vertex_fog ? asm_::r(temps.fog) : code_constant(color));
		}

		insert_before_return(stage, assemble([&](auto& a)
		{
			emit_output(a, temps, options, screen.register_);
		}));

		declare_resources(stage);
		finish_stage(stage);
	}

	void convert_alpha_test(shader_stage& stage)
	{
		remove_msaa_test(stage);
		bind_constants(stage);
		bind_resources(stage);
		fold_constants(stage.instructions());
		finish_stage(stage);
	}

	void keep_alpha_test(shader_stage& stage)
	{
		remove_msaa_test(stage);
		const auto outputs = stage.program.get_signatures()[alys::shader::chunk_osgn];
		for (const auto& output : outputs)
		{
			remove_output(stage, D3D10_SB_OPERAND_TYPE_OUTPUT, output.register_, utils::string::to_lower(output.name), output.semantic_index);
		}

		remove_dead_code(stage.instructions());
		remove_unread_inputs(stage);
	}
}
