#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class com_world
	{
	public:
		static void read(zone_reader32& reader, ComWorld* asset);
	};
}
