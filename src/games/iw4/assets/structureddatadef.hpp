#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class structured_data_def
	{
	public:
		static void read(zone_reader32& reader, StructuredDataDefSet* asset);
	};
}
