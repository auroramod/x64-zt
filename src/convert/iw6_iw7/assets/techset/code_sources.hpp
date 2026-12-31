#pragma once

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	std::optional<std::uint32_t> get_code_constant(std::uint32_t source);
	std::optional<dxbc::literal_row> get_fixed_constant(std::uint32_t source);
	std::uint32_t get_code_texture(std::uint32_t source);
}
