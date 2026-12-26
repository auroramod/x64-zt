#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class font
	{
	public:
		static void read(zone_reader32& reader, Font_s* asset);
	};
}
