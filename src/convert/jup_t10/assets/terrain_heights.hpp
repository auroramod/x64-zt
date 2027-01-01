#pragma once

#include "terrain_data.hpp"

namespace zonetool::jup::converter::t10::terrain_heights
{
	terrain_data::grid<unsigned short> read(const StTerrain* asset, const StTerrainSurface& surface);
}
