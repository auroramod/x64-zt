#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::world_lights
	{
		void set_sun_only_casters(std::vector<char> surfaces);

		void build(zonetool::iw7::GfxWorld* world, utils::memory::allocator& allocator);
	}
}
