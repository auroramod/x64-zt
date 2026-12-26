#include <std_include.hpp>
#include "vertexshader.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			dxbc::operand_t instance_operand(const std::uint32_t buffer, const std::uint32_t row, const std::uint32_t component)
			{
				dxbc::operand_t operand = asm_::cb(buffer, row);
				const alys::shader::operand_proxy instance = asm_::r(TEMP_INSTANCE);
				operand.indices[1].representation = D3D10_SB_OPERAND_INDEX_IMMEDIATE32_PLUS_RELATIVE;
				operand.indices[1].value.uint32 = row;
				operand.indices[1].extra_operand = std::make_shared<dxbc::operand_t>(instance.select(component + 1).scalar());
				return operand;
			}

			dxbc::operand_t swizzled(const dxbc::operand_t& operand, const char* components)
			{
				return alys::shader::operand_proxy(operand).select(components).swz();
			}

			dxbc::operand_t masked(const std::uint32_t temp, const char* components)
			{
				const alys::shader::operand_proxy operand = asm_::r(temp);
				return operand.select(components).mask();
			}

			void emit_ambient_sun_weight(alys::shader::assembler& a, const light_slot& sun)
			{
				const auto direction = constant_operand(get_light_constant(zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION, sun), 0, sun.is_dynamic);
				constexpr auto epsilon = std::numeric_limits<float>::min();
				a.max(masked(TEMP_INSTANCE, "x"), swizzled(direction, "zzzz"), asm_::l(epsilon, epsilon, epsilon, epsilon));
				a.div(masked(TEMP_LIGHTING, "w"), swizzled(asm_::r(TEMP_LIGHTING), "wwww"), swizzled(asm_::r(TEMP_INSTANCE), "xxxx")); // iw6 0x140637C55
				if (current_source_game() != source_game::iw3)
				{
					a.mul(masked(TEMP_LIGHTING, "w"), swizzled(asm_::r(TEMP_LIGHTING), "wwww"), asm_::l(0.25f, 0.25f, 0.25f, 0.25f)); // iw5mp 0x6768E0
				}
			}

			dxbc::instruction_list create_prologue(const vertex_options& options, const std::uint32_t instance_register, const bool has_ambient)
			{
				const auto lighting_constant = has_ambient ? zonetool::iw6::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT : zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS;
				return dxbc::assemble([&](alys::shader::assembler& a)
				{
					if (options.is_instanced)
					{
						const alys::shader::operand_proxy instance = asm_::v(instance_register);
						a.ishl(masked(TEMP_INSTANCE, "x"), instance.select("x").scalar(), dxbc::uint_literal(2));
						a.mov(masked(TEMP_INSTANCE, "y"), instance.select("x").scalar());
					}

					const auto eye_offset = constant_operand(zonetool::iw6::CONST_SRC_CODE_EYEOFFSET, 0, false);
					for (auto i = 0u; i < 4; i++)
					{
						const auto row = options.is_instanced
							? instance_operand(CB_INSTANCE_WORLD, i, 0)
							: constant_operand(zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, i, false);
						if (i == 3)
						{
							a.mov(masked(TEMP_WORLD + i, "xyzw"), swizzled(row, "xyzw"));
							continue;
						}

						constexpr std::array offsets{"xxxx", "yyyy", "zzzz"};
						a.mov(masked(TEMP_WORLD + i, "xyz"), swizzled(row, "xyzz"));
						a.add(masked(TEMP_WORLD + i, "w"), swizzled(row, "wwww"), dxbc::negate(swizzled(eye_offset, offsets[i])));
					}

					for (auto i = 0u; i < 4; i++)
					{
						const auto row = constant_operand(zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, i, false);
						const auto target = TEMP_WORLD_VIEW_PROJECTION + i;
						a.mul(masked(target, "xyzw"), swizzled(row, "xxxx"), swizzled(asm_::r(TEMP_WORLD), "xyzw"));
						a.mad(masked(target, "xyzw"), swizzled(row, "yyyy"), swizzled(asm_::r(TEMP_WORLD + 1), "xyzw"), swizzled(asm_::r(target), "xyzw"));
						a.mad(masked(target, "xyzw"), swizzled(row, "zzzz"), swizzled(asm_::r(TEMP_WORLD + 2), "xyzw"), swizzled(asm_::r(target), "xyzw"));
						a.mad(masked(target, "xyzw"), swizzled(row, "wwww"), swizzled(asm_::r(TEMP_WORLD + 3), "xyzw"), swizzled(asm_::r(target), "xyzw"));
					}

					const auto lighting = options.is_instanced ? instance_operand(CB_INSTANCE_LIGHTING, 0, 1) : constant_operand(lighting_constant, 0, false);
					a.mov(masked(TEMP_LIGHTING, "xyzw"), swizzled(lighting, "xyzw"));
					if (has_ambient && options.sun)
					{
						emit_ambient_sun_weight(a, *options.sun);
					}
				});
			}

			sm3_to_dxbc::constant_value bind_constant(const MaterialShaderArgument& argument, const std::uint32_t row, const vertex_options& options)
			{
				const auto source_row = argument.u.codeConst.firstRow + row;
				switch (argument.u.codeConst.index)
				{
				case zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0:
					return dxbc::operand_t(asm_::r(TEMP_WORLD + source_row));
				case zonetool::iw5::CONST_SRC_CODE_BASE_LIGHTING_COORDS:
				case zonetool::iw5::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT:
					return dxbc::operand_t(asm_::r(TEMP_LIGHTING));
				case zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0:
					if (options.is_model)
					{
						return dxbc::operand_t(asm_::r(TEMP_WORLD_VIEW_PROJECTION + source_row));
					}

					break;
				default:
					break;
				}

				return bind_code_constant(argument, row, {}, options.drops_fog);
			}

			std::map<std::uint16_t, sm3_to_dxbc::constant_value> bind_constants(const MaterialPass& pass, const register_map& registers, const vertex_options& options)
			{
				std::map<std::uint16_t, sm3_to_dxbc::constant_value> constants;
				for (const auto& argument : std::span(pass.args.get(), argument_count(pass)))
				{
					switch (argument.type)
					{
					case zonetool::iw5::MTL_ARG_MATERIAL_VERTEX_CONST:
						constants[argument.dest] = dxbc::operand_t(asm_::cb(CB_MATERIAL, registers.vertex_rows.at(argument.u.nameHash)));
						break;
					case zonetool::iw5::MTL_ARG_LITERAL_VERTEX_CONST:
					{
						const auto literal = *argument.u.literalConst.get();
						constants[argument.dest] = dxbc::float_row(literal[0], literal[1], literal[2], literal[3]);
						break;
					}
					case zonetool::iw5::MTL_ARG_CODE_VERTEX_CONST:
						for (auto row = 0u; row < argument.u.codeConst.rowCount; row++)
						{
							constants[static_cast<std::uint16_t>(argument.dest + row)] = bind_constant(argument, row, options);
						}

						break;
					default:
						break;
					}
				}

				return constants;
			}

			bool has_code_constant(const MaterialPass& pass, const unsigned int index)
			{
				const std::span arguments(pass.args.get(), argument_count(pass));
				return std::ranges::any_of(arguments, [&](const MaterialShaderArgument& argument)
				{
					const auto is_code_constant = argument.type == zonetool::iw5::MTL_ARG_CODE_VERTEX_CONST || argument.type == zonetool::iw5::MTL_ARG_CODE_PIXEL_CONST;
					return is_code_constant && argument.u.codeConst.index == index;
				});
			}

			std::set<std::uint32_t> get_prim_rows(const vertex_program& program)
			{
				const auto rows = program.usage.rows.find(CB_PER_PRIM);
				return rows == program.usage.rows.end() ? std::set<std::uint32_t>{} : rows->second;
			}
		}

		bool samples_ambient(const MaterialPass& pass) // iw3mp 0x614360
		{
			return current_source_game() == source_game::iw3
				&& has_code_constant(pass, zonetool::iw5::CONST_SRC_CODE_BASE_LIGHTING_COORDS)
				&& !has_code_constant(pass, zonetool::iw5::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE);
		}

		bool uses_ambient(const MaterialPass& pass)
		{
			return has_code_constant(pass, zonetool::iw5::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT) || samples_ambient(pass);
		}

		std::uint32_t get_interpolator(const sm3_to_dxbc::semantic& semantic)
		{
			switch (semantic.first)
			{
			case d3d9_shader::usage::position:
				return 0;
			case d3d9_shader::usage::color:
				return 1u + semantic.second;
			case d3d9_shader::usage::texcoord:
				return 3u + semantic.second;
			default:
				throw std::runtime_error(utils::string::va("interpolator semantic %u is not supported", static_cast<std::uint32_t>(semantic.first)));
			}
		}

		const char* get_semantic_name(const d3d9_shader::usage usage)
		{
			switch (usage)
			{
			case d3d9_shader::usage::position:
				return "SV_POSITION";
			case d3d9_shader::usage::color:
				return "COLOR";
			case d3d9_shader::usage::normal:
				return "NORMAL";
			case d3d9_shader::usage::texcoord:
				return "TEXCOORD";
			default:
				throw std::runtime_error(utils::string::va("shader semantic %u is not supported", static_cast<std::uint32_t>(usage)));
			}
		}

		vertex_program convert_vertex_shader(const MaterialPass& pass, const register_map& registers, const vertex_options& options)
		{
			const auto shader = pass.vertexShader.get();
			const auto program = d3d9_shader::parse({shader->prog.loadDef.program.get(), shader->prog.loadDef.programSize});

			sm3_to_dxbc::program_layout layout{};
			sm3_to_dxbc::bindings bindings{};
			bindings.first_temp = TEMP_COUNT;
			bindings.constants = bind_constants(pass, registers, options);

			vertex_program result{};
			for (const auto& input : program.inputs)
			{
				const auto register_ = static_cast<std::uint32_t>(layout.inputs.size());
				if (bindings.inputs.try_emplace({input.semantic, input.semantic_index}, asm_::v(register_)).second)
				{
					layout.inputs.emplace_back(get_semantic_name(input.semantic), input.semantic_index, register_, std::uint8_t{0xF});
					result.inputs.emplace_back(input);
				}
			}

			const auto instance_register = static_cast<std::uint32_t>(layout.inputs.size());
			if (options.is_instanced)
			{
				layout.inputs.emplace_back("SV_InstanceID", 0u, instance_register, std::uint8_t{0x1});
				layout.buffer_sizes = {{CB_INSTANCE_WORLD, 512}, {CB_INSTANCE_LIGHTING, 128}};
			}

			for (const auto& output : program.outputs)
			{
				const sm3_to_dxbc::semantic semantic{output.semantic, output.semantic_index};
				if (result.outputs.emplace(semantic).second)
				{
					const auto register_ = get_interpolator(semantic);
					bindings.outputs[semantic] = asm_::o(register_);
					layout.outputs.emplace_back(get_semantic_name(output.semantic), output.semantic_index, register_, std::uint8_t{0xF});
				}
			}

			const auto has_ambient = uses_ambient(pass);
			auto code = create_prologue(options, instance_register, has_ambient);
			if (samples_ambient(pass))
			{
				const auto register_ = get_interpolator(ambient_semantic);
				result.outputs.emplace(ambient_semantic);
				layout.outputs.emplace_back(get_semantic_name(ambient_semantic.first), ambient_semantic.second, register_, std::uint8_t{0xF});
				std::ranges::move(dxbc::assemble([&](alys::shader::assembler& a)
				{
					const alys::shader::operand_proxy output = asm_::o(register_);
					a.mov(output.select("xyzw").mask(), swizzled(asm_::r(TEMP_LIGHTING), "xyzw"));
				}), std::back_inserter(code));
			}

			auto fragment = sm3_to_dxbc::translate(program, bindings);
			std::ranges::move(fragment.code, std::back_inserter(code));

			const auto name = std::string(options.is_instanced ? "instanced_" : "") + shader->name.get();
			static_cast<shader_program&>(result) = make_program(name.data(), sm3_to_dxbc::build(alys::shader::vertexshader, layout, std::move(code), fragment.used, name));
			result.uses_ambient = has_ambient;
			return result;
		}

		bool can_instance(const vertex_program& program)
		{
			const auto rows = get_prim_rows(program);
			return !rows.empty() && *rows.rbegin() <= find_constant_range(zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS, false).row;
		}

		std::uint8_t get_precompiled_index(const vertex_program& program, const shader_program& pixel)
		{
			const auto uses_lightmap = pixel.usage.textures.contains(2) || pixel.usage.textures.contains(3);
			if (!can_instance(program) || uses_lightmap)
			{
				return 0;
			}

			if (!get_prim_rows(program).contains(find_constant_range(zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS, false).row))
			{
				return zonetool::iw6::PRECOMPILED_INDEX_UNLIT;
			}

			return program.uses_ambient ? zonetool::iw6::PRECOMPILED_INDEX_AMBIENT : zonetool::iw6::PRECOMPILED_INDEX_LIT;
		}
	}
}
