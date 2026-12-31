#include <std_include.hpp>

#include "../../include.hpp"
#include "light_scale.hpp"

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		std::optional<std::uint32_t> get_light_index(const std::uint16_t index)
		{
			if (index >= zonetool::h1::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_0 && index <= zonetool::h1::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_3)
			{
				return static_cast<std::uint32_t>(index - zonetool::h1::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_0);
			}

			if (index >= zonetool::h1::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_0 && index <= zonetool::h1::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_3)
			{
				return static_cast<std::uint32_t>(index - zonetool::h1::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_0);
			}

			for (auto light = 0; light < 4; light++)
			{
				if (index == zonetool::h1::CONST_SRC_CODE_LIGHT_DIFFUSE + (light * 9) ||
					index == zonetool::h1::CONST_SRC_CODE_LIGHT_SPECULAR + (light * 9))
				{
					return static_cast<std::uint32_t>(light);
				}
			}

			return {};
		}

		std::optional<std::uint32_t> find_light_index(const light_colors_t& colors, const alys::shader::detail::operand_t& operand)
		{
			if (operand.type != D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER || operand.indices[0].value.uint32 != cb_index_t::object)
			{
				return {};
			}

			const auto light = colors.lights.find(operand.indices[1].value.uint32);
			return light == colors.lights.end() ? std::nullopt : std::optional{light->second};
		}

		alys::shader::operand_proxy::with_components get_light_type(alys::shader::assembler& a, const std::uint32_t temp, const std::uint32_t light_types_dest,
			const std::uint32_t light_index, const alys::shader::detail::operand_t& color)
		{
			const auto light_types = asm_::cb(cb_index_t::object, light_types_dest);
			if (!color.indices[1].extra_operand)
			{
				return light_types.select(alys::shader::component_x + light_index);
			}

			const auto type = asm_::r(temp);
			const alys::shader::operand_proxy index = *color.indices[1].extra_operand;
			const auto component = alys::shader::component_x + color.indices[1].extra_operand->components.names[0];
			a.ieq(type.xyzw(), index.select(component, component, component, component), dxbc::uint_literals(0 - light_index, 1 - light_index, 2 - light_index, 3 - light_index));
			a.and_(type.xyzw(), type.xyzw(), light_types.xyzw());
			a.dp4(type.x(), type.xyzw(), asm_::l(1.0f, 1.0f, 1.0f, 1.0f));
			return type.x();
		}

		void write_scaled_color(alys::shader::assembler& a, const std::uint32_t temp, const alys::shader::detail::operand_t& color)
		{
			a.mul(asm_::r(temp).xyzw(), alys::shader::operand_proxy(color).xyzw(), asm_::l(1.0f / 1550.0f, 1.0f / 1550.0f, 1.0f / 1550.0f, 1.0f));
		}

		void write_scaled_local_color(alys::shader::assembler& a, const std::uint32_t temp, const alys::shader::operand_proxy::with_components& light_type,
			const alys::shader::detail::operand_t& color)
		{
			const auto scale = asm_::r(temp);
			a.lt(scale.x(), light_type.scalar(), asm_::l(2.0f));
			a.movc(scale.xyzw(), scale.select("xxxx"), asm_::l(1.0f, 1.0f, 1.0f, 1.0f), asm_::l(1.0f / 1550.0f, 1.0f / 1550.0f, 1.0f / 1550.0f, 1.0f));
			a.mul(scale.xyzw(), alys::shader::operand_proxy(color).xyzw(), scale.xyzw());
		}
	}

	bool is_light_technique(const std::uint32_t tech_type)
	{
		switch (tech_type % (zonetool::h1::TECHNIQUE_INSTANCED_LIT - zonetool::h1::TECHNIQUE_LIT))
		{
		case zonetool::h1::TECHNIQUE_LIT_SPOT:
		case zonetool::h1::TECHNIQUE_LIT_SPOT_SHADOW:
		case zonetool::h1::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS:
		case zonetool::h1::TECHNIQUE_LIT_OMNI:
		case zonetool::h1::TECHNIQUE_LIT_OMNI_SHADOW:
		case zonetool::h1::TECHNIQUE_LIT_SPOT_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_SPOT_SHADOW_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_OMNI_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_OMNI_SHADOW_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT:
		case zonetool::h1::TECHNIQUE_LIGHT_OMNI:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_STENCIL:
		case zonetool::h1::TECHNIQUE_LIGHT_OMNI_STENCIL:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_OMNI_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_SPOT_STENCIL_DFOG:
		case zonetool::h1::TECHNIQUE_LIGHT_OMNI_STENCIL_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS:
		case zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS:
		case zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING:
		case zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING:
		case zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_DYNAMIC_BRANCHING_DFOG:
		case zonetool::h1::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_DFOG:
			return true;
		default:
			return false;
		}
	}

	std::string scale_light_colors(const std::string& program, const zonetool::h1::MaterialPass& pass)
	{
		light_colors_t colors{};
		for (const auto& arg : std::span{pass.args, static_cast<std::size_t>(pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount)})
		{
			if (arg.type != zonetool::h1::MTL_ARG_CODE_CONST)
			{
				continue;
			}

			if (arg.u.codeConst.index == zonetool::h1::CONST_SRC_CODE_LIGHT_DYN_TYPES)
			{
				colors.light_types_dest = arg.dest;
			}
			else if (const auto light = get_light_index(arg.u.codeConst.index))
			{
				colors.lights.emplace(arg.dest, *light);
			}
		}

		if (colors.lights.empty())
		{
			return program;
		}

		std::uint32_t cb_sizes[cb_index_t::count]{};
		calculate_cb_sizes(pass, cb_sizes, shader_flag_pixel_shader);

		std::uint32_t first_temp = 0;
		return alys::shader::patch_shader(program, [&](alys::shader::assembler& a, alys::shader::detail::instruction_t& instruction)
		{
			if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_TEMPS)
			{
				auto& temp_count = instruction.operands[0].custom.u.value;
				first_temp = temp_count;
				temp_count += 3;
				return false;
			}

			if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER)
			{
				const auto buffer = instruction.operands[0].indices[0].value.uint32;
				if (buffer < cb_index_t::count)
				{
					auto& size = instruction.operands[0].indices[1].value.uint32;
					size = std::max(size, cb_sizes[buffer]);
				}
				return false;
			}

			if (instruction.opcode.type >= D3D10_SB_OPCODE_DCL_RESOURCE)
			{
				return false;
			}

			auto temp = first_temp;
			for (auto& operand : std::span{instruction.operands}.subspan(std::min<std::size_t>(instruction.operands.size(), 1)))
			{
				const auto light = find_light_index(colors, operand);
				if (!light)
				{
					continue;
				}

				if (colors.light_types_dest)
				{
					write_scaled_local_color(a, temp, get_light_type(a, temp, *colors.light_types_dest, *light, operand), operand);
				}
				else
				{
					write_scaled_color(a, temp, operand);
				}

				operand = dxbc::as_temp(operand, temp++);
			}

			return false;
		});
	}
}
