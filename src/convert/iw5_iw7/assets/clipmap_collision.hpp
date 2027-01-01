#pragma once

#include <string>
#include <vector>

#include "../include.hpp"
#include <iw7/common/clip_collision.hpp>

namespace zonetool::iw5
{
	namespace converter::iw7
	{
		namespace collision
		{
			using havok_triangle = zonetool::iw7::clip_collision::havok_triangle;
			using convex_hull = zonetool::iw7::clip_collision::convex_hull;
			using brush_model = zonetool::iw7::clip_collision::brush_model;
			using world_collision = zonetool::iw7::clip_collision::world_collision;

			unsigned int iw7_material_crc(int surface_flags);

			zonetool::iw7::clip_collision::source make_source(clipMap_t* clipmap);

			std::vector<havok_triangle> extract(clipMap_t* clipmap, float scale_override = 0.0f);
			world_collision extract_world(clipMap_t* clipmap);
			std::vector<brush_model> extract_brush_models(clipMap_t* clipmap);
			std::vector<convex_hull> extract_phys_collmap(const PhysCollmap* collmap);
		}
	}
}
