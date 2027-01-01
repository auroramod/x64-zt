#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class fx
	{
	public:
		static void read(zone_reader32& reader, FxEffectDef* asset);
	};
}
