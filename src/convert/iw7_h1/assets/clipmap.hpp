#pragma once

namespace zonetool::iw7::converter::h1::clipmap
{
	using vec3 = std::array<float, 3>;

	struct collision_triangle
	{
		std::array<vec3, 3> verts;
		std::uint16_t material;
	};

	struct collision_material
	{
		int contents;
		int surface_flags;

		auto operator<=>(const collision_material&) const = default;
	};

	struct collision_group
	{
		std::vector<collision_triangle> triangles;
		int contents;
	};

	void dump(clipMap_t* asset);
	void dump_map_ents(MapEnts* asset);
	std::vector<std::string> scriptable_animations();
	void finish();
}
