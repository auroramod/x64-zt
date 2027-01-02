#pragma once

#include "terrain_ground.hpp"

namespace zonetool::jup::converter::t10::terrain_decals
{
	struct corner
	{
		std::array<float, 2> position;
		std::array<float, 2> texture_coord;
		float opacity;
	};

	struct texture_axes
	{
		std::array<float, 3> u;
		std::array<float, 3> v;
	};

	struct decal
	{
		const StTerrainDecal* source;
		unsigned int order;
		unsigned int material;
		std::vector<std::vector<corner>> polygons;
	};

	void build(const std::vector<terrain_surfaces::ground>& grounds, terrain_surfaces::world_terrain& terrain);
	void dump_materials(const terrain_surfaces::world_terrain& terrain);
}
