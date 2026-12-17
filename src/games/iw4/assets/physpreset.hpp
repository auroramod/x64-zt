#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class phys_preset
	{
	public:
		static void read(zone_reader32& reader, PhysPreset* asset);
	};
}
