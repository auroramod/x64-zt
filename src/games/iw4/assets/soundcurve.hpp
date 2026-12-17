#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class sound_curve
	{
	public:
		static void read(zone_reader32& reader, SndCurve* asset);
	};
}
