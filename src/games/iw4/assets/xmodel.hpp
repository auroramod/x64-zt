#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class xmodel
	{
	public:
		static void read(zone_reader32& reader, XModel* asset);
	};
}
