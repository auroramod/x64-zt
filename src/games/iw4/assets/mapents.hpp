#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class map_ents
	{
	public:
		static void read(zone_reader32& reader, MapEnts* asset);
		static void dump(MapEnts* asset);
	};
}
