#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class game_world_mp
	{
	public:
		static void read(zone_reader32& reader, GameWorldMp* asset);
	};
}
