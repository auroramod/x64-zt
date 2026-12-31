#include <std_include.hpp>
#include "cloud_shadow.hpp"

namespace zonetool::t7::converter::h1::shader_join
{
	namespace
	{
		using alys::shader::detail::instruction_t;
		using alys::shader::detail::operand_t;
		namespace detail = alys::shader::detail;

		constexpr std::uint32_t primary_lightmap = 2; // 0x1405C10B0

		std::uint32_t slot_of(const operand_t& operand)
		{
			return operand.indices[0].value.uint32;
		}

		bool is_lightmap_sample(const instruction_t& instruction)
		{
			return instruction.opcode.type == D3D10_SB_OPCODE_SAMPLE && slot_of(instruction.operands[2]) == primary_lightmap
				&& instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP && std::popcount(instruction.operands[0].components.mask) == 1
				&& instruction.operands[1].type == D3D10_SB_OPERAND_TYPE_INPUT;
		}

		bool reads(const operand_t& operand, const operand_t& target)
		{
			return operand.type == D3D10_SB_OPERAND_TYPE_TEMP && slot_of(operand) == slot_of(target)
				&& operand.components.names[0] == static_cast<std::uint32_t>(std::countr_zero(static_cast<unsigned int>(target.components.mask)));
		}

		bool writes(const instruction_t& instruction, const operand_t& target)
		{
			return !instruction.operands.empty() && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP
				&& slot_of(instruction.operands[0]) == slot_of(target) && (instruction.operands[0].components.mask & target.components.mask);
		}

		std::optional<std::size_t> find_blend(const std::vector<instruction_t>& light, const std::size_t sample) // baked + (live - baked) * share
		{
			const auto& baked = light[sample].operands[0];
			for (auto i = sample + 1; i + 1 < light.size() && !writes(light[i], baked); i++)
			{
				const auto& difference = light[i];
				const auto& blend = light[i + 1];
				if (difference.opcode.type == D3D10_SB_OPCODE_ADD && reads(difference.operands[1], baked) && !difference.operands[1].extensions.empty()
					&& difference.operands[2].type == D3D10_SB_OPERAND_TYPE_TEMP && blend.opcode.type == D3D10_SB_OPCODE_MAD
					&& reads(blend.operands[2], difference.operands[0]) && reads(blend.operands[3], baked))
				{
					return i;
				}
			}

			return {};
		}
	}

	bool shade_live_sun(std::vector<instruction_t>& light, const std::uint32_t work)
	{
		const auto sample = std::ranges::find_if(light, is_lightmap_sample);
		if (sample == light.end())
		{
			return false;
		}

		const auto first = static_cast<std::size_t>(sample - light.begin());
		const auto blend = find_blend(light, first);
		if (!blend)
		{
			return false;
		}

		auto cloud = light[first];
		cloud.operands[0] = detail::create_operand(D3D10_SB_OPERAND_TYPE_TEMP, 1u, {work});
		cloud.operands[2] = detail::create_operand(D3D10_SB_OPERAND_TYPE_RESOURCE, "yyyy", {primary_lightmap});

		auto shade = detail::create_instruction(D3D10_SB_OPCODE_MUL);
		shade.operands = {detail::create_operand(D3D10_SB_OPERAND_TYPE_TEMP, 2u, {work}), light[*blend].operands[2],
			detail::create_operand(D3D10_SB_OPERAND_TYPE_TEMP, "xxxx", {work})};
		light[*blend].operands[2] = detail::create_operand(D3D10_SB_OPERAND_TYPE_TEMP, "yyyy", {work});
		light.insert(light.begin() + static_cast<std::ptrdiff_t>(*blend), std::move(shade));
		light.insert(light.begin() + static_cast<std::ptrdiff_t>(first) + 1, std::move(cloud));
		return true;
	}
}
