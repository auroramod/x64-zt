#pragma once

namespace zonetool::jup::converter::t10::st_terrain
{
	bool is_supported(const StTerrain* asset);
	bool draws_ground(const StTerrain* asset);
	void dump(StTerrain* asset);
}
