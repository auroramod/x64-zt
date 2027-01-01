#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class gfx_world
	{
	public:
		static void read(zone_reader32& reader, GfxWorld* asset);
	};
}
