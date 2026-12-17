#include <std_include.hpp>
#include "mapents.hpp"

namespace zonetool::t7
{
	void map_ents::read(auto& reader, MapEnts* asset)
	{
		reader.read_string(asset->name);
		reader.read_array(asset->entityString, 0, asset->numEntityChars);
		reader.read_array(asset->trigger.models, 3, asset->trigger.count);
		reader.read_array(asset->trigger.hulls, 3, asset->trigger.hullCount);
		reader.read_array(asset->trigger.slabs, 3, asset->trigger.slabCount);
	}

	void ttf::read(auto& reader, TTFDef* asset)
	{
		reader.read_string(asset->name);
		reader.read_array(asset->file, 15, asset->fileLen + 1);
	}
}

namespace zonetool::t7
{
	template void map_ents::read(zone_reader&, MapEnts*);
	template void map_ents::read(zone_script_writer&, MapEnts*);
	template void ttf::read(zone_reader&, TTFDef*);
	template void ttf::read(zone_script_writer&, TTFDef*);
}
