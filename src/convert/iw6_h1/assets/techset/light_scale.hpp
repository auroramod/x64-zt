#pragma once

#include "shader_args.hpp"

namespace zonetool::iw6::converter::h1::techset
{
	struct light_colors_t
	{
		std::unordered_map<std::uint32_t, std::uint32_t> lights;
		std::optional<std::uint32_t> light_types_dest;
	};

	bool is_light_technique(std::uint32_t tech_type);
	std::string scale_light_colors(const std::string& program, const zonetool::h1::MaterialPass& pass);
}
