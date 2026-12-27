#include <std_include.hpp>

#include "../../include.hpp"
#include "../vertexdecl.hpp"
#include "light_merge.hpp"
#include "light_scale.hpp"
#include "ocean.hpp"
#include "shader_program.hpp"
#include "source_maps.hpp"

#include <h1/assets/domainshader.hpp>
#include <h1/assets/hullshader.hpp>
#include <h1/assets/pixelshader.hpp>
#include <h1/assets/vertexshader.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		using alys::shader::assembler;
		using dxbc::instruction_list;
		using dxbc::instruction_t;

		const std::array<std::pair<shader_type_e, shader_type_flag_e>, 4> shader_stages
		{{
			{shader_type_vertex_shader, shader_flag_vertex_shader},
			{shader_type_hull_shader, shader_flag_hull_shader},
			{shader_type_domain_shader, shader_flag_domain_shader},
			{shader_type_pixel_shader, shader_flag_pixel_shader},
		}};

		const std::vector<light_group_t> light_groups
		{
			{
				.dest = zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING,
				.cucoloris_dest = zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS,
				.types =
				{
					TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING,
					TECHNIQUE_LIT_DIR_SHADOW_OMNI_SHADOW,
					TECHNIQUE_LIT_DIR_SHADOW_OMNI,
					TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW,
					TECHNIQUE_LIT_DIR_SHADOW_SPOT,
					TECHNIQUE_LIT_DIR_OMNI_SHADOW,
					TECHNIQUE_LIT_DIR_OMNI,
					TECHNIQUE_LIT_DIR_SPOT_SHADOW,
					TECHNIQUE_LIT_DIR_SPOT,
				},
				.cucoloris_types =
				{
					TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS,
					TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW_CUCOLORIS,
					TECHNIQUE_LIT_DIR_SPOT_SHADOW_CUCOLORIS,
				},
			},
			{
				.dest = zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING,
				.cucoloris_dest = zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS,
				.types =
				{
					TECHNIQUE_LIT_DYNAMIC_BRANCHING,
					TECHNIQUE_LIT_OMNI_SHADOW_OMNI_SHADOW,
					TECHNIQUE_LIT_OMNI_SHADOW_OMNI,
					TECHNIQUE_LIT_OMNI_OMNI_SHADOW,
					TECHNIQUE_LIT_OMNI_OMNI,
					TECHNIQUE_LIT_SPOT_SHADOW_OMNI_SHADOW,
					TECHNIQUE_LIT_SPOT_SHADOW_OMNI,
					TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW,
					TECHNIQUE_LIT_SPOT_SHADOW_SPOT,
					TECHNIQUE_LIT_SPOT_OMNI_SHADOW,
					TECHNIQUE_LIT_SPOT_OMNI,
					TECHNIQUE_LIT_SPOT_SPOT_SHADOW,
					TECHNIQUE_LIT_SPOT_SPOT,
				},
				.cucoloris_types =
				{
					TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS,
					TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW_CUCOLORIS,
					TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW,
					TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW_CUCOLORIS,
					TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT,
					TECHNIQUE_LIT_SPOT_SPOT_SHADOW_CUCOLORIS,
					TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI_SHADOW,
					TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI,
				},
			},
		};

		std::string get_program(const MaterialPass& pass, const shader_type_e type)
		{
			switch (type)
			{
			case shader_type_vertex_shader: return techset::get_program(pass.vertexShader);
			case shader_type_hull_shader: return techset::get_program(pass.hullShader);
			case shader_type_domain_shader: return techset::get_program(pass.domainShader);
			case shader_type_pixel_shader: return techset::get_program(pass.pixelShader);
			default: return {};
			}
		}

		std::uint32_t& get_slot(instruction_t& instruction)
		{
			return instruction.operands[0].indices[0].value.uint32;
		}

		bool is_input_dcl(const std::uint32_t opcode)
		{
			return opcode >= D3D10_SB_OPCODE_DCL_INPUT && opcode <= D3D10_SB_OPCODE_DCL_INPUT_PS_SIV;
		}

		bool is_output_dcl(const std::uint32_t opcode)
		{
			return opcode >= D3D10_SB_OPCODE_DCL_OUTPUT && opcode <= D3D10_SB_OPCODE_DCL_OUTPUT_SIV;
		}

		bool is_raw_resource_access(const std::uint32_t opcode)
		{
			switch (opcode)
			{
			case D3D11_SB_OPCODE_DCL_RESOURCE_RAW:
			case D3D11_SB_OPCODE_DCL_RESOURCE_STRUCTURED:
			case D3D11_SB_OPCODE_LD_RAW:
			case D3D11_SB_OPCODE_STORE_RAW:
			case D3D11_SB_OPCODE_LD_STRUCTURED:
			case D3D11_SB_OPCODE_STORE_STRUCTURED:
				return true;
			default:
				return false;
			}
		}

		bool is_comparison_sample(const std::uint32_t opcode)
		{
			return opcode == D3D10_SB_OPCODE_SAMPLE_C ||
				opcode == D3D10_SB_OPCODE_SAMPLE_C_LZ ||
				opcode == D3D11_SB_OPCODE_GATHER4_C ||
				opcode == D3D11_SB_OPCODE_GATHER4_PO_C;
		}

		std::optional<std::uint32_t> get_resource_dimension(const instruction_t& instruction)
		{
			for (const auto& extension : instruction.opcode.extensions)
			{
				if (extension.type == D3D11_SB_EXTENDED_OPCODE_RESOURCE_DIM)
				{
					return extension.values[0];
				}
			}

			return {};
		}

		void remap_slot(const merge_data_t& tech, const slot_map& map, std::uint32_t& slot, const char* kind)
		{
			const auto iter = map.find(static_cast<std::uint16_t>(slot));
			if (iter == map.end())
			{
				ZONETOOL_ERROR("Technique '%s' reads %s %u without an argument!", tech.tech->hdr.name, kind, slot);
				return;
			}

			slot = iter->second;
		}

		void remap_operands(const merge_data_t& tech, const shader_type_e type, instruction_t& instruction)
		{
			for (auto& operand : instruction.operands)
			{
				switch (operand.type)
				{
				case D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER:
				{
					const auto buffer = operand.indices[0].value.uint32;
					if (buffer < cb_index_t::count)
					{
						remap_slot(tech, tech.dest_map[type][buffer], operand.indices[1].value.uint32, "constant");
					}
					break;
				}
				case D3D10_SB_OPERAND_TYPE_RESOURCE:
				{
					if (!is_raw_resource_access(instruction.opcode.type))
					{
						remap_slot(tech, tech.resource_map[type], operand.indices[0].value.uint32, "texture");
					}
					break;
				}
				case D3D10_SB_OPERAND_TYPE_SAMPLER:
				{
					remap_slot(tech, tech.sampler_map[type], operand.indices[0].value.uint32, "sampler");
					break;
				}
				default:
					break;
				}
			}
		}

		std::string remap_program(const merge_data_t& tech, const merge_stage_t& stage)
		{
			return alys::shader::patch_shader(get_program(tech.tech->passArray[0], stage.type), [&](assembler&, instruction_t& instruction)
			{
				if (instruction.opcode.type != D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER)
				{
					remap_operands(tech, stage.type, instruction);
				}
				else if (const auto buffer = get_slot(instruction); buffer < cb_index_t::count)
				{
					instruction.operands[0].indices[1].value.uint32 = stage.cb_sizes[buffer];
				}

				return false;
			});
		}

		void add_mode(std::unordered_map<std::uint32_t, std::uint32_t>& modes, const std::uint32_t slot, const std::uint32_t mode, const merge_data_t& tech)
		{
			if (const auto [iter, is_new] = modes.emplace(slot, mode); !is_new && iter->second != mode)
			{
				ZONETOOL_ERROR("Technique '%s' uses the merged slot %u with two types!", tech.tech->hdr.name, slot);
			}
		}

		void set_modes(declaration_map& declarations, const std::unordered_map<std::uint32_t, std::uint32_t>& modes)
		{
			for (auto& [slot, declaration] : declarations)
			{
				if (const auto mode = modes.find(slot); mode != modes.end())
				{
					declaration.opcode.controls = static_cast<std::uint16_t>(mode->second);
				}
			}
		}

		void add_interface_slot(declaration_map& declarations, const instruction_t& instruction)
		{
			const auto [iter, is_new] = declarations.emplace(instruction.operands[0].indices[0].value.uint32, instruction);
			if (!is_new)
			{
				iter->second.operands[0].components.mask |= instruction.operands[0].components.mask;
			}
		}

		std::string serialize(const instruction_list& instructions)
		{
			alys::shader::shader_object shader;
			auto a = shader.get_assembler();
			for (const auto& instruction : instructions)
			{
				a(instruction);
			}

			return shader.serialize();
		}

		void add_light_variant(std::vector<light_variant_t>& variants, instruction_list instructions, const std::uint32_t tech_type)
		{
			const auto code = serialize(instructions);
			auto variant = std::ranges::find(variants, code, &light_variant_t::code);
			if (variant == variants.end())
			{
				variant = variants.insert(variants.end(), {code, std::move(instructions), {}, variants.empty()});
			}

			if (const auto setup = get_light_setup(tech_type))
			{
				variant->setups.push_back(*setup);
			}

			if (is_db_tech(tech_type))
			{
				for (auto& other : variants)
				{
					other.is_fallback = &other == &*variant;
				}
			}
		}

		void write_light_match(assembler& a, const alys::shader::operand_proxy& match, const light_setup_t& setup, const light_dests_t& dests)
		{
			const auto types = asm_::cb(cb_index_t::object, dests.types);
			const auto shadow_types = asm_::cb(cb_index_t::object, dests.shadow_types);

			a.eq(match.select("xy").mask(), types.select("xyxx").swz(), asm_::l(static_cast<float>(setup.l0), static_cast<float>(setup.l1), 0.0f, 0.0f));
			a.eq(match.select("zw").mask(), shadow_types.select("xxxy").swz(), asm_::l(0.0f, 0.0f, static_cast<float>(setup.s0), static_cast<float>(setup.s1)));
			a.and_(match.select("xy").mask(), match.select("xyxx").swz(), match.select("zwzz").swz());
			a.and_(match.select("x").mask(), match.select("xxxx").swz(), match.select("yyyy").swz());
		}

		void write_light_variants(assembler& a, const std::vector<light_variant_t>& variants, const light_dests_t& dests)
		{
			if (variants.size() > 1)
			{
				a.eq(asm_::r0.x(), asm_::cb(cb_index_t::object, dests.count).x(), asm_::l(2.0f));
				a.if_nz(asm_::r0.x());

				for (const auto& variant : variants)
				{
					if (variant.is_fallback)
					{
						continue;
					}

					write_light_match(a, asm_::r0, variant.setups[0], dests);
					for (const auto& setup : std::span{variant.setups}.subspan(1))
					{
						write_light_match(a, asm_::r1, setup, dests);
						a.or_(asm_::r0.x(), asm_::r0.x(), asm_::r1.x());
					}

					a.if_nz(asm_::r0.x());
					for (const auto& instruction : variant.instructions)
					{
						a(instruction);
					}
					a.endif();
				}

				a.endif();
			}

			for (const auto& instruction : std::ranges::find(variants, true, &light_variant_t::is_fallback)->instructions)
			{
				a(instruction);
			}
		}

		std::string merge_programs(const std::vector<merge_data_t>& techs, const merge_stage_t& stage, const light_dests_t& dests)
		{
			std::uint32_t temp_count = 2;
			bool is_dynamic[cb_index_t::count]{};
			declaration_map inputs;
			declaration_map outputs;
			declaration_map resources;
			declaration_map samplers;
			std::unordered_map<std::uint32_t, std::uint32_t> resource_modes;
			std::unordered_map<std::uint32_t, std::uint32_t> sampler_modes;
			std::vector<light_variant_t> variants;

			for (const auto& tech : techs)
			{
				const auto program = get_program(tech.tech->passArray[0], stage.type);
				if (program.empty())
				{
					continue;
				}

				instruction_list instructions;
				auto shader = alys::shader::shader_object::parse(program);
				for (auto& instruction : shader.get_instructions())
				{
					const auto opcode = instruction.opcode.type;
					if (is_input_dcl(opcode))
					{
						add_interface_slot(inputs, instruction);
					}
					else if (is_output_dcl(opcode))
					{
						add_interface_slot(outputs, instruction);
					}
					else if (opcode == D3D10_SB_OPCODE_DCL_RESOURCE || opcode == D3D10_SB_OPCODE_DCL_SAMPLER)
					{
						const auto is_resource = opcode == D3D10_SB_OPCODE_DCL_RESOURCE;
						const auto& map = is_resource ? tech.resource_map[stage.type] : tech.sampler_map[stage.type];
						if (const auto slot = map.find(static_cast<std::uint16_t>(get_slot(instruction))); slot != map.end())
						{
							get_slot(instruction) = slot->second;
							(is_resource ? resources : samplers)[slot->second] = instruction;
						}
					}
					else if (opcode == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER)
					{
						if (get_slot(instruction) < cb_index_t::count && instruction.opcode.controls == D3D10_SB_CONSTANT_BUFFER_DYNAMIC_INDEXED)
						{
							is_dynamic[get_slot(instruction)] = true;
						}
					}
					else if (opcode == D3D10_SB_OPCODE_DCL_TEMPS)
					{
						temp_count = std::max(temp_count, instruction.operands[0].custom.u.value);
					}
					else if (!dxbc::is_declaration(instruction))
					{
						remap_operands(tech, stage.type, instruction);
						for (const auto& operand : instruction.operands)
						{
							if (operand.type == D3D10_SB_OPERAND_TYPE_RESOURCE && !is_raw_resource_access(opcode))
							{
								if (const auto dimension = get_resource_dimension(instruction))
								{
									add_mode(resource_modes, operand.indices[0].value.uint32, *dimension, tech);
								}
							}
							else if (operand.type == D3D10_SB_OPERAND_TYPE_SAMPLER && opcode != D3D10_1_SB_OPCODE_LOD)
							{
								add_mode(sampler_modes, operand.indices[0].value.uint32,
									is_comparison_sample(opcode) ? D3D10_SB_SAMPLER_MODE_COMPARISON : D3D10_SB_SAMPLER_MODE_DEFAULT, tech);
							}
						}

						instructions.push_back(instruction);
					}
				}

				add_light_variant(variants, std::move(instructions), tech.type);
			}

			set_modes(resources, resource_modes);
			set_modes(samplers, sampler_modes);

			const auto write_declarations = [](assembler& a, declaration_map& declarations)
			{
				for (const auto& declaration : declarations | std::views::values)
				{
					a(declaration);
				}
				declarations.clear();
				return true;
			};

			auto has_buffers = false;
			auto has_code = false;
			return alys::shader::patch_shader(get_program(techs[0].tech->passArray[0], stage.type), [&](assembler& a, instruction_t& instruction)
			{
				const auto opcode = instruction.opcode.type;
				if (is_input_dcl(opcode))
				{
					return write_declarations(a, inputs);
				}

				if (is_output_dcl(opcode))
				{
					return write_declarations(a, outputs);
				}

				if (opcode == D3D10_SB_OPCODE_DCL_RESOURCE)
				{
					return write_declarations(a, resources);
				}

				if (opcode == D3D10_SB_OPCODE_DCL_SAMPLER)
				{
					return write_declarations(a, samplers);
				}

				if (opcode == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER && get_slot(instruction) < cb_index_t::count)
				{
					for (auto buffer = 0u; !has_buffers && buffer < cb_index_t::count; buffer++)
					{
						if (stage.cb_sizes[buffer])
						{
							get_slot(instruction) = buffer;
							instruction.operands[0].indices[1].value.uint32 = stage.cb_sizes[buffer];
							instruction.opcode.controls = static_cast<std::uint16_t>(is_dynamic[buffer]
								? D3D10_SB_CONSTANT_BUFFER_DYNAMIC_INDEXED
								: D3D10_SB_CONSTANT_BUFFER_IMMEDIATE_INDEXED);
							a(instruction);
						}
					}
					has_buffers = true;
					return true;
				}

				if (opcode == D3D10_SB_OPCODE_DCL_TEMPS)
				{
					instruction.operands[0].custom.u.value = temp_count;
					return false;
				}

				if (dxbc::is_declaration(instruction))
				{
					return false;
				}

				if (!has_code)
				{
					write_light_variants(a, variants, dests);
					has_code = true;
				}
				return true;
			});
		}

		bool is_reserved_slot(const std::uint8_t sampler_flags, const std::uint16_t slot) // reflection probe, lightmaps
		{
			return slot >= 1 && slot <= 3 && (sampler_flags & (1 << (slot - 1))) != 0;
		}

		std::uint16_t take_slot(const std::uint8_t sampler_flags, std::uint16_t& next_slot)
		{
			const auto slot = next_slot++;
			while (is_reserved_slot(sampler_flags, next_slot))
			{
				next_slot++;
			}

			return slot;
		}

		bool is_same_arg(const zonetool::h1::MaterialShaderArgument& a, const zonetool::h1::MaterialShaderArgument& b)
		{
			if (a.type != b.type)
			{
				return false;
			}

			return a.type == zonetool::h1::MTL_ARG_LITERAL_CONST
				? std::equal(a.u.literalConst, a.u.literalConst + 4, b.u.literalConst)
				: a.u.nameHash == b.u.nameHash;
		}

		void add_merged_arg(merged_args_t& merged, merge_data_t& tech, zonetool::h1::MaterialShaderArgument arg,
			std::vector<zonetool::h1::MaterialShaderArgument>& args, const cb_index_t buffer)
		{
			const auto is_texture = arg.type == zonetool::h1::MTL_ARG_CODE_TEXTURE || arg.type == zonetool::h1::MTL_ARG_MATERIAL_TEXTURE;
			const auto is_sampler = arg.type == zonetool::h1::MTL_ARG_CODE_SAMPLER || arg.type == zonetool::h1::MTL_ARG_MATERIAL_SAMPLER;
			const auto source = arg.dest;

			zonetool::h1::MaterialShaderArgument* existing_arg = nullptr;
			for (auto* list : {&merged.args.prim_args, &merged.args.obj_args, &merged.args.stable_args})
			{
				const auto existing = std::ranges::find_if(*list, std::bind_front(is_same_arg, arg));
				if (existing != list->end() && (list == &args || is_texture || is_sampler))
				{
					existing_arg = &*existing;
					break;
				}
			}

			if (existing_arg)
			{
				existing_arg->shader |= arg.shader;
				arg.dest = existing_arg->dest;
			}
			else
			{
				if (is_texture || is_sampler)
				{
					arg.dest = take_slot(merged.sampler_flags, is_texture ? merged.next_resource : merged.next_sampler);
				}
				else if (buffer != stable_material)
				{
					arg.dest = merged.next_rows[buffer];
					merged.next_rows[buffer] += get_arg_rows(arg);
				}

				args.push_back(arg);
			}

			for (const auto& [type, flag] : shader_stages)
			{
				if ((arg.shader & flag) == 0)
				{
					continue;
				}

				auto& map = is_texture ? tech.resource_map[type] : is_sampler ? tech.sampler_map[type] : tech.dest_map[type][buffer];
				for (auto row = 0; row < get_arg_rows(arg); row++)
				{
					map[static_cast<std::uint16_t>(source + row)] = static_cast<std::uint16_t>(arg.dest + row);
				}
			}
		}

		void add_merged_args(merged_args_t& merged, merge_data_t& tech, utils::memory::allocator& allocator)
		{
			const auto args = convert_args(tech.tech, tech.tech->passArray[0], tech.type, allocator);
			for (const auto& arg : args.prim_args)
			{
				add_merged_arg(merged, tech, arg, merged.args.prim_args, primitive);
			}

			for (const auto& arg : args.obj_args)
			{
				add_merged_arg(merged, tech, arg, merged.args.obj_args, object);
			}

			for (const auto& arg : args.stable_args)
			{
				add_merged_arg(merged, tech, arg, merged.args.stable_args, arg.type == zonetool::h1::MTL_ARG_MATERIAL_CONST ? stable_material : stable);
			}
		}

		std::uint16_t add_merged_const(std::vector<zonetool::h1::MaterialShaderArgument>& args, std::uint16_t& next_row,
			const std::uint16_t index, const std::uint8_t shader_flags)
		{
			for (auto& arg : args)
			{
				if (arg.type == zonetool::h1::MTL_ARG_CODE_CONST && arg.u.codeConst.index == index)
				{
					arg.shader |= shader_flags;
					return arg.dest;
				}
			}

			add_const_arg(shader_flags, next_row, index, args);
			return next_row++;
		}

		bool has_programs(const MaterialPass& pass)
		{
			return (!pass.vertexShader || pass.vertexShader->prog.loadDef.program) &&
				(!pass.hullShader || pass.hullShader->prog.loadDef.program) &&
				(!pass.domainShader || pass.domainShader->prog.loadDef.program) &&
				(!pass.pixelShader || pass.pixelShader->prog.loadDef.program);
		}

		zonetool::h1::MaterialTechnique* merge_techniques(std::vector<merge_data_t>& techs, utils::memory::allocator& allocator)
		{
			const auto* base = techs[0].tech;
			const auto& base_pass = base->passArray[0];
			if (base->hdr.passCount != 1)
			{
				ZONETOOL_ERROR("Technique '%s' has %d passes, only the first pass is merged!", base->hdr.name, base->hdr.passCount);
			}

			auto* new_tech = allocator.allocate<zonetool::h1::MaterialTechnique>();
			auto& new_pass = new_tech->passArray[0];
			std::memcpy(&new_pass, &base_pass, sizeof(MaterialPass));
			copy_pass_zone_fields(base_pass, new_pass);
			if (base_pass.vertexDecl)
			{
				new_pass.vertexDecl = vertexdecl::convert(base_pass.vertexDecl, allocator);
			}

			merged_args_t merged{};
			for (const auto& tech : techs)
			{
				merged.sampler_flags |= tech.tech->passArray[0].customSamplerFlags;
			}

			for (auto& tech : techs)
			{
				for (std::uint16_t slot = 1; slot <= 3; slot++)
				{
					if (is_reserved_slot(merged.sampler_flags, slot))
					{
						tech.resource_map[shader_type_pixel_shader][slot] = slot;
						tech.sampler_map[shader_type_pixel_shader][slot] = slot;
					}
				}

				const auto& pass = tech.tech->passArray[0];
				if (!has_programs(pass))
				{
					ZONETOOL_FATAL("Cannot dump this zone without having the following zones loaded: \ncode_post_gfx_mp, \ntechsets_code_post_gfx_mp, \ntechsets_common_mp, \ntechsets_common_core_mp");
				}

				new_tech->hdr.flags |= tech.tech->hdr.flags;
				new_pass.pixelOutputMask |= pass.pixelOutputMask;
				new_pass.customBufferFlags |= pass.customBufferFlags;
				add_merged_args(merged, tech, allocator);
			}

			new_pass.customSamplerFlags = merged.sampler_flags;
			new_pass.customBufferFlags = convert_custom_buffer_flags(new_pass.customBufferFlags, base->hdr.name);

			auto& [prim_args, obj_args, stable_args] = merged.args;
			const auto eye_offset_matrix = std::ranges::find_if(stable_args, [](const zonetool::h1::MaterialShaderArgument& arg)
			{
				return arg.type == zonetool::h1::MTL_ARG_CODE_CONST && arg.u.codeConst.index == zonetool::h1::CONST_SRC_CODE_WORLD_MATRIX_EYE_OFFSET;
			});

			const auto is_ocean = std::string{base->hdr.name}.contains("ocean") && eye_offset_matrix != stable_args.end();
			const auto eye_offset_source = is_ocean ? eye_offset_matrix->dest : 0;
			const auto eye_offset_dest = is_ocean
				? add_merged_const(stable_args, merged.next_rows[stable], zonetool::h1::CONST_SRC_CODE_EYEOFFSET, shader_flag_vertex_shader)
				: 0;

			std::uint8_t light_stages = shader_flag_vertex_shader | shader_flag_pixel_shader;
			if (base_pass.hullShader || base_pass.domainShader || base_pass.stageConfig == 1)
			{
				light_stages |= shader_flag_hull_shader | shader_flag_domain_shader;
			}

			auto& next_object_row = merged.next_rows[object];
			const light_dests_t dests
			{
				.types = add_merged_const(obj_args, next_object_row, zonetool::h1::CONST_SRC_CODE_LIGHT_DYN_TYPES, light_stages),
				.shadow_types = add_merged_const(obj_args, next_object_row, zonetool::h1::CONST_SRC_CODE_LIGHT_DYN_SHADOW_TYPES, light_stages),
				.count = add_merged_const(obj_args, next_object_row, zonetool::h1::CONST_SRC_CODE_LIGHT_DYN_COUNT, light_stages),
			};

			if (merged.next_sampler > 16 || merged.next_resource > 128)
			{
				ZONETOOL_ERROR("Technique '%s' uses %d samplers and %d resources!", base->hdr.name, merged.next_sampler, merged.next_resource);
			}

			set_pass_args(new_pass, merged.args, allocator);

			auto name = std::string{base->hdr.name};
			for (const auto& [type, flag] : shader_stages)
			{
				if (get_program(base_pass, type).empty())
				{
					continue;
				}

				merge_stage_t stage{.type = type};
				calculate_cb_sizes(new_pass, stage.cb_sizes, flag);

				switch (type)
				{
				case shader_type_vertex_shader:
				{
					auto program = merge_programs(techs, stage, dests);
					if (is_ocean)
					{
						program = move_ocean_eye_offset(program, eye_offset_source, eye_offset_dest);
					}

					new_pass.vertexShader = create_shader<zonetool::h1::MaterialVertexShader>(program, allocator);
					zonetool::h1::vertex_shader::dump(new_pass.vertexShader);
					name += new_pass.vertexShader->name;
					break;
				}
				case shader_type_hull_shader:
					new_pass.hullShader = create_shader<zonetool::h1::MaterialHullShader>(remap_program(techs[0], stage), allocator);
					zonetool::h1::hull_shader::dump(new_pass.hullShader);
					name += new_pass.hullShader->name;
					break;
				case shader_type_domain_shader:
					new_pass.domainShader = create_shader<zonetool::h1::MaterialDomainShader>(remap_program(techs[0], stage), allocator);
					zonetool::h1::domain_shader::dump(new_pass.domainShader);
					name += new_pass.domainShader->name;
					break;
				case shader_type_pixel_shader:
					new_pass.pixelShader = create_shader<zonetool::h1::MaterialPixelShader>(scale_light_colors(merge_programs(techs, stage, dests), new_pass), allocator);
					zonetool::h1::pixel_shader::dump(new_pass.pixelShader);
					name += new_pass.pixelShader->name;
					break;
				default:
					break;
				}
			}

			const auto hash = utils::cryptography::crc32::compute(reinterpret_cast<const std::uint8_t*>(name.data()), name.size());
			new_tech->hdr.name = allocator.duplicate_string(std::format("{:08X}", hash));
			new_tech->hdr.passCount = 1;
			return new_tech;
		}

		zonetool::h1::MaterialTechnique* convert_light_group(const MaterialTechniqueSet* asset, const zonetool::h1::MaterialTechniqueSet* new_asset,
			const std::vector<std::uint32_t>& types, const std::uint32_t variant, utils::memory::allocator& allocator)
		{
			std::vector<merge_data_t> techs;
			for (const auto type : types)
			{
				const auto has_same_lights = [&](const merge_data_t& tech)
				{
					return get_light_setup(tech.type) == get_light_setup(type);
				};

				if (asset->techniques[type] && std::ranges::none_of(techs, has_same_lights))
				{
					techs.push_back({.type = type, .tech = asset->techniques[type]});
				}
			}

			if (techs.empty())
			{
				return nullptr;
			}

			for (const auto lit : {variant + TECHNIQUE_LIT, variant + TECHNIQUE_LIT_DFOG})
			{
				if (techs[0].tech == asset->techniques[lit])
				{
					return new_asset->techniques[technique_index_map.at(lit)];
				}
			}

			return merge_techniques(techs, allocator);
		}

		void convert_light_group(const MaterialTechniqueSet* asset, zonetool::h1::MaterialTechniqueSet* new_asset, const light_group_t& group,
			const std::uint32_t variant, const std::uint32_t source_offset, const std::uint32_t dest_offset, utils::memory::allocator& allocator)
		{
			auto types = group.types;
			auto cucoloris_types = group.cucoloris_types;
			for (auto* list : {&types, &cucoloris_types})
			{
				for (auto& type : *list)
				{
					type += source_offset;
				}
			}

			new_asset->techniques[group.dest + dest_offset] = convert_light_group(asset, new_asset, types, variant, allocator);

			const auto has_cucoloris = std::ranges::any_of(cucoloris_types, [&](const std::uint32_t type)
			{
				return asset->techniques[type] && std::ranges::none_of(types, [&](const std::uint32_t plain_type)
				{
					return asset->techniques[plain_type] == asset->techniques[type];
				});
			});

			if (has_cucoloris)
			{
				cucoloris_types.insert(cucoloris_types.end(), types.begin(), types.end());
				new_asset->techniques[group.cucoloris_dest + dest_offset] = convert_light_group(asset, new_asset, cucoloris_types, variant, allocator);
			}
		}

		void fill_technique(zonetool::h1::MaterialTechniqueSet* asset, const std::uint32_t dest, const std::uint32_t source)
		{
			if (!asset->techniques[dest])
			{
				asset->techniques[dest] = asset->techniques[source];
			}
		}

		void fill_lit_techniques(zonetool::h1::MaterialTechniqueSet* asset, const std::uint32_t first, const std::uint32_t last)
		{
			auto* lit = asset->techniques[first];
			const auto techniques = std::span{asset->techniques}.subspan(first, last - first + 1);
			if (std::ranges::all_of(techniques, [&](const auto* technique) { return !technique || technique == lit; }))
			{
				std::ranges::fill(techniques, lit);
			}
		}
	}

	void merge_light_techniques(const MaterialTechniqueSet* asset, zonetool::h1::MaterialTechniqueSet* new_asset, utils::memory::allocator& allocator)
	{
		for (auto i = 0u; i < 4; i++)
		{
			const auto variant = i * (TECHNIQUE_INSTANCED_LIT - TECHNIQUE_LIT);
			const auto new_variant = i * (zonetool::h1::TECHNIQUE_INSTANCED_LIT - zonetool::h1::TECHNIQUE_LIT);
			for (const auto& group : light_groups)
			{
				convert_light_group(asset, new_asset, group, variant, variant, new_variant, allocator);
				convert_light_group(asset, new_asset, group, variant, variant + TECHNIQUE_LIT_DFOG - TECHNIQUE_LIT,
					new_variant + zonetool::h1::TECHNIQUE_LIT_DFOG - zonetool::h1::TECHNIQUE_LIT, allocator);
			}
		}
	}

	void fill_light_techniques(zonetool::h1::MaterialTechniqueSet* asset)
	{
		for (auto i = 0u; i < 4; i++)
		{
			const auto variant = i * (zonetool::h1::TECHNIQUE_INSTANCED_LIT - zonetool::h1::TECHNIQUE_LIT);
			fill_lit_techniques(asset, variant + zonetool::h1::TECHNIQUE_LIT, variant + zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING);
			fill_lit_techniques(asset, variant + zonetool::h1::TECHNIQUE_LIT_DFOG, variant + zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_DFOG);

			for (const auto& [dest, source] : {
				std::pair{zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS, zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING},
				std::pair{zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS, zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING},
				std::pair{zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS_DFOG, zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_DFOG},
				std::pair{zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS_DFOG, zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_DFOG},
				std::pair{zonetool::h1::TECHNIQUE_LIGHT_SPOT_DFOG, zonetool::h1::TECHNIQUE_LIGHT_SPOT},
				std::pair{zonetool::h1::TECHNIQUE_LIGHT_OMNI_DFOG, zonetool::h1::TECHNIQUE_LIGHT_OMNI},
				std::pair{zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_DFOG, zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW},
				std::pair{zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS_DFOG, zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS}})
			{
				fill_technique(asset, variant + dest, variant + source);
			}
		}
	}
}
