#pragma once

namespace zonetool::t7
{
	namespace converter::iw7
	{
		namespace gfxworld
		{
			zonetool::iw7::GfxWorld* convert(GfxWorld* asset, utils::memory::allocator& allocator);
			void dump(GfxWorld* asset);

			void set_umbra_smallest_hole(float units);
		}
	}
}
