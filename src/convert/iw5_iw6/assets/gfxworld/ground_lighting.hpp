#pragma once
#include "../../include.hpp"

#include <map>

namespace zonetool::iw5::converter::iw6
{
	namespace gfxworld
	{
		class sight_trace
		{
		public:
			explicit sight_trace(const clipMap_t* clip_map);

			bool is_blocked(const float start[3], const float end[3]) const;

		private:
			struct segment
			{
				const float* start;
				float delta[3];
				float mins[3];
				float maxs[3];
			};

			void collect_brushes(const cLeafBrushNode_s* node, std::vector<bool>& reached);
			bool is_blocked_by_brush(const segment& line, unsigned short index) const;
			bool is_blocked_by_tree(const segment& line, const CollisionAabbTree& tree) const;
			bool is_blocked_by_triangle(const segment& line, const vec3_t* verts, const unsigned short* indices) const;

			const clipMap_t* clip_map_;
			std::vector<unsigned short> brushes_;
			std::vector<const CollisionAabbTree*> trees_;
		};

		class ground_lighting
		{
		public:
			ground_lighting(const GfxWorld* world, const clipMap_t* clip_map, const ComWorld* com_world);

			GfxColor sample(const float origin[3], unsigned char primary_light) const;
			void unpack(const GfxColor& color, unsigned char primary_light, float (&result)[4]) const;

		private:
			struct corner
			{
				const GfxLightGridEntry* entry;
				float origin[3];
				float weight;
			};

			using cell_position = std::array<unsigned int, 3>;

			bool is_sun(unsigned char primary_light) const;
			bool is_corner_visible(const corner& corner, const float origin[3]) const;
			bool is_better_light(unsigned char current, unsigned char candidate, float current_weight, float weight) const;
			std::array<corner, 8> find_corners(const cell_position& base, const float origin[3]) const;
			unsigned int select_light(std::array<corner, 8>& corners, const float origin[3], unsigned char primary_light) const;
			float get_light_visibility(const std::array<corner, 8>& corners, unsigned int light) const;
			unsigned int find_default_color(const cell_position& base) const;

			const GfxWorld* world_;
			const ComWorld* com_world_;
			sight_trace trace_;
			std::map<cell_position, const GfxLightGridEntry*> cells_;
		};
	}
}
