#include <std_include.hpp>

#include "../../include.hpp"
#include "ocean.hpp"
#include "shader_args.hpp"
#include "shader_program.hpp"

#include <formats/shaders/dxbc.hpp>
#include <h1/assets/vertexshader.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	std::string move_ocean_eye_offset(const std::string& program, const std::uint32_t source_row, const std::uint32_t dest_row)
	{
		return alys::shader::patch_shader(program, [&](alys::shader::assembler&, alys::shader::detail::instruction_t& instruction)
		{
			if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER && instruction.operands[0].indices[0].value.uint32 == stable)
			{
				auto& size = instruction.operands[0].indices[1].value.uint32;
				size = std::max(size, dest_row + 1);
				return false;
			}

			if (instruction.opcode.type != D3D10_SB_OPCODE_ADD || instruction.operands.size() != 3)
			{
				return false;
			}

			auto& operand = instruction.operands[2];
			if (operand.type == D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER &&
				operand.indices[0].value.uint32 == stable &&
				operand.indices[1].value.uint32 == source_row &&
				operand.components.selection_mode == D3D10_SB_OPERAND_4_COMPONENT_SWIZZLE_MODE)
			{
				operand.indices[1].value.uint32 = dest_row;
			}

			return false;
		});
	}

	void add_ocean_eye_offset(const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass, std::vector<zonetool::h1::MaterialShaderArgument>& stable_args,
		utils::memory::allocator& allocator)
	{
		const auto program = get_program(pass.vertexShader);
		const auto matrix = std::ranges::find_if(stable_args, [](const zonetool::h1::MaterialShaderArgument& arg)
		{
			return arg.type == zonetool::h1::MTL_ARG_CODE_CONST && arg.u.codeConst.index == zonetool::h1::CONST_SRC_CODE_WORLD_MATRIX_EYE_OFFSET;
		});

		if (program.empty() || matrix == stable_args.end())
		{
			return;
		}

		auto eye_offset = *matrix;
		eye_offset.u.codeConst.index = zonetool::h1::CONST_SRC_CODE_EYEOFFSET;
		eye_offset.dest = get_next_free_dest(stable_args);

		auto* shader = create_shader<zonetool::h1::MaterialVertexShader>(move_ocean_eye_offset(program, matrix->dest, eye_offset.dest), allocator);
		shader->name = allocator.duplicate_string(game::add_source_postfix(std::format("{}_{}", pass.vertexShader->name, shader->name), game::iw6));
		stable_args.push_back(eye_offset);

		new_pass.vertexShader = shader;
		zonetool::h1::vertex_shader::dump(shader);
	}
}
