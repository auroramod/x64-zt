#include <std_include.hpp>
#include "localize.hpp"

namespace zonetool::t7
{
	void localize::read(auto& reader, LocalizeEntry* asset)
	{
		reader.read_string(asset->value);
		reader.read_string(asset->name);
	}
}

namespace zonetool::t7
{
	template void localize::read(zone_reader&, LocalizeEntry*);
	template void localize::read(zone_script_writer&, LocalizeEntry*);
}
