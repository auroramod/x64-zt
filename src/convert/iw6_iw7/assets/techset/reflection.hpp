#pragma once

#include "stage.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	enum reflection_probe_grid : std::uint32_t
	{
		PROBE_GRID_ELEMENT = 64, // after the 64 probes
	};

	struct probe_temps
	{
		std::uint32_t world;
		std::uint32_t direction;
		std::uint32_t cell; // first word, last word, word, mask
		std::uint32_t state; // free weight, probe, weight, distance
		std::uint32_t local;
		std::uint32_t axis;
		std::uint32_t value;
		std::uint32_t extra;
		std::uint32_t color; // w: lod
	};

	void convert_reflections(shader_stage& stage, std::uint32_t position_input);
}
