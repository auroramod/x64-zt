#pragma once

#include <array>
#include <cfloat>

namespace zonetool::t7
{
	namespace converter::iw7
	{
		namespace gfxworld
		{
			struct play_area
			{
				std::array<float, 2> mins = { FLT_MAX, FLT_MAX };
				std::array<float, 2> maxs = { -FLT_MAX, -FLT_MAX };
			};

			zonetool::iw7::GfxWorld* convert(GfxWorld* asset, utils::memory::allocator& allocator);
			void dump(GfxWorld* asset);

			void set_umbra_smallest_hole(float units);
			void set_play_area(const play_area& area);
		}
	}
}
