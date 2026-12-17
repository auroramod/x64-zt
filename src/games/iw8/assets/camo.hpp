#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class camo
	{
	public:
		using struct_164 = Camo_164;
		static void read(zone_reader& reader, Camo* asset);
		static void read_164(zone_reader& reader, Camo_164* raw, Camo* asset);
	};
}
