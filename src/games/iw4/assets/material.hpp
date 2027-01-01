#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class material
	{
	public:
		static void read(zone_reader32& reader, Material* asset);
	};
}
