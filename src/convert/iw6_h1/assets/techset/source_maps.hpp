#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	extern const std::unordered_map<std::uint16_t, std::uint16_t> const_src_code_map;
	extern const std::unordered_map<std::uint16_t, std::uint16_t> texture_src_code_map;
	extern const std::unordered_map<std::int32_t, std::int32_t> technique_index_map;
	extern const std::unordered_map<std::uint32_t, std::array<float, 4>> hardcoded_consts;
}
