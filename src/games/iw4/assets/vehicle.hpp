#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class vehicle
	{
	public:
		static void read(zone_reader32& reader, VehicleDef* asset);
	};
}
