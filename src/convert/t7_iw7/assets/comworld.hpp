#pragma once

namespace zonetool::t7
{
	namespace converter::iw7
	{
		namespace comworld
		{
			zonetool::iw7::ComWorld* convert(ComWorld* asset, const GfxWorld* world, utils::memory::allocator& allocator);
			void dump(ComWorld* asset, const GfxWorld* world);
			void export_flicker(const GfxWorld* world);

			const zonetool::iw7::ComWorld* converted();
			const ComWorld* source();
			unsigned int remap_light(unsigned int t7_index);
		}
	}
}
