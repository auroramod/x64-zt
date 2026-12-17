#include <std_include.hpp>
#include "mapents.hpp"

namespace zonetool::iw4
{
	void map_ents::read(zone_reader32& reader, MapEnts* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.read_array(asset->entityString, 0, asset->numEntityChars);
		reader.read_array(asset->trigger.models, 3, asset->trigger.count);
		reader.read_array(asset->trigger.hulls, 3, asset->trigger.hullCount);
		reader.read_array(asset->trigger.slabs, 3, asset->trigger.slabCount);

		if (const auto stages = reader.read_array(asset->stages, 3, static_cast<unsigned char>(asset->stageCount)))
		{
			for (auto i = 0; i < static_cast<unsigned char>(asset->stageCount); i++)
			{
				reader.read_string(stages[i].name);
			}
		}
		reader.pop_stream();
	}

	void map_ents::dump(MapEnts* asset)
	{
		filesystem::file file(asset->name.get() + ".ents"s);
		file.open("wb");

		if (file.get_fp() && asset->numEntityChars > 0)
		{
			file.write(asset->entityString.get(), asset->numEntityChars, 1);
		}

		file.close();
	}
}
