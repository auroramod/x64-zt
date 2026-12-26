#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class leaderboard
	{
	public:
		static void read(zone_reader32& reader, LeaderboardDef* asset);
	};
}
