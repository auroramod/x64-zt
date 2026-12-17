#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class xanim_parts
	{
	public:
		static void read(zone_reader32& reader, XAnimParts* asset);
	};
}
