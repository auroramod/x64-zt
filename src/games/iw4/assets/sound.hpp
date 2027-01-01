#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class sound
	{
	public:
		static void read(zone_reader32& reader, snd_alias_list_t* asset);
		static void read_custom(zone_reader32& reader, SndAliasCustom& sound);
	};
}
