#pragma once
#include "geometry.hpp"

namespace zonetool::iw8::converter::h1::clipmap
{
	struct source_tag
	{
		std::uint32_t contents;
		std::uint32_t surface_flags;
	};

	struct source_triangle
	{
		std::array<vec3, 3> verts;
		source_tag tag;
	};

	struct source_hull
	{
		std::vector<vec3> points;
		source_tag tag;
	};

	struct source_mesh
	{
		std::vector<source_triangle> triangles;
		std::vector<source_hull> hulls;
	};

	std::vector<source_mesh> read_shape_list(std::string_view tagfile);
}
