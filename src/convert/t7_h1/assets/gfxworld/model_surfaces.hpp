#pragma once

#include "../gfxworld.hpp"

namespace zonetool::t7::converter::h1::gfxworld
{
	class play_area
	{
	public:
		explicit play_area(const NavMeshData* navmesh);

		float distance(const float (&origin)[3]) const; // 0 without a navmesh
		float nearest(const float (&origin)[3]) const; // walkable point

	private:
		std::vector<std::array<float, 3>> points_;
	};

	std::string get_world_material_name(const Material* material);
	std::unordered_set<const XModel*> find_repeated_foliage(const GfxWorld* world, const play_area& area); // too many triangles for copies in the world
	std::unordered_set<unsigned int> find_unevenly_lit(const world_build& build, const play_area& area, const std::unordered_set<const XModel*>& foliage);
	bool add_model_surfaces(world_build& build, const GfxStaticModelDrawInst& inst, const play_area& area, bool is_unevenly_lit); // a large model needs a lightmap, not one light grid sample
}
