#pragma once
#include "../iw5.hpp"

namespace zonetool::iw5
{
	class structured_data_def
	{
	public:
		static void read(zone_reader32& reader, StructuredDataDefSet* asset);
	};
}
