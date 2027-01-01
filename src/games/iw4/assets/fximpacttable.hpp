#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class impact_fx
	{
	public:
		static void read(zone_reader32& reader, FxImpactTable* asset);
	};
}
