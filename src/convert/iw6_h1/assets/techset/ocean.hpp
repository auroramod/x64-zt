#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	std::string move_ocean_eye_offset(const std::string& program, std::uint32_t source_row, std::uint32_t dest_row);
	void add_ocean_eye_offset(const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass, std::vector<zonetool::h1::MaterialShaderArgument>& stable_args,
		utils::memory::allocator& allocator);
}
