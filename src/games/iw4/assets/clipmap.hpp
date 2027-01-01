#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class clip_map
	{
	public:
		static void read(zone_reader32& reader, clipMap_t* asset);
	};
}
