#pragma once
#include "../iw5.hpp"

namespace zonetool::iw5
{
	class leaderboard
	{
	public:
		static void read(zone_reader32& reader, LeaderboardDef* asset);
	};
}
