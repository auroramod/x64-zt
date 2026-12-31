#pragma once

namespace zonetool::jup::converter::t10::terrain_light
{
	std::optional<std::array<float, 3>> sample_irradiance(const zonetool::t10::GfxLightGridChunkList& grid, const std::array<float, 3>& position,
		const std::array<float, 3>& normal);
}
