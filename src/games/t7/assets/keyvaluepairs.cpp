#include <std_include.hpp>
#include "keyvaluepairs.hpp"

namespace zonetool::t7
{
	void key_value_pairs::read(auto& reader, KeyValuePairs* asset)
	{
		reader.read_string(asset->name);
		if (const auto pairs = reader.read_array(asset->keyValuePairs, 7, asset->numVariables))
		{
			for (auto i = 0; i < asset->numVariables; i++)
			{
				reader.read_string(pairs[i].value);
			}
		}
	}

	void bg_cache::read(auto& reader, BGCache* asset)
	{
		reader.read_string(asset->name);
		reader.read_array(asset->defs, 3, asset->defCount);
	}
}

namespace zonetool::t7
{
	template void key_value_pairs::read(zone_reader&, KeyValuePairs*);
	template void key_value_pairs::read(zone_script_writer&, KeyValuePairs*);
	template void bg_cache::read(zone_reader&, BGCache*);
	template void bg_cache::read(zone_script_writer&, BGCache*);
}
