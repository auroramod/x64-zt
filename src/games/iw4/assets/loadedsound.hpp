#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class loaded_sound
	{
	public:
		static void read(zone_reader32& reader, LoadedSound* asset);
	};
}
