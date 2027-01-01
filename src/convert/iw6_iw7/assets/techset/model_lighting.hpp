#pragma once

#include "pixel.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	struct model_probe_temps
	{
		std::uint32_t address; // w: sun visibility
		std::uint32_t direction;
		std::uint32_t basis; // 3 temps
		std::uint32_t low; // 4 temps, even coefficients
		std::uint32_t high; // 4 temps, odd coefficients
		std::uint32_t color;
	};

	void remove_lookup_scale(shader_stage& stage);
	void convert_model_lighting(shader_stage& stage, const pixel_temps& temps, const vertex_outputs& vertex, bool lit);
}
