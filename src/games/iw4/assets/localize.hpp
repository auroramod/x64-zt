#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class localize
	{
	public:
		static void read(zone_reader32& reader, LocalizeEntry* asset);
		static void dump(LocalizeEntry* asset);
	};
}
