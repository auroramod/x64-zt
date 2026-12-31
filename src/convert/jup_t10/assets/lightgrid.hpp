#pragma once

namespace zonetool::jup::converter::t10::lightgrid
{
	struct chunk_bounds
	{
		vec3_t min;
		vec3_t max;
		unsigned int dim[3];
		float cell_size;
	};

	std::optional<chunk_bounds> volume_bounds(const GfxLightGridVolume* volume);
	std::optional<zonetool::t10::GfxWorldFallbackProbe> volume_fallback_probe(const GfxLightGridVolume* volume);
	zonetool::t10::GfxLightGridChunkList* convert_volume(const GfxLightGridVolume* volume, const std::string& zone_name, utils::memory::allocator& allocator);
}
