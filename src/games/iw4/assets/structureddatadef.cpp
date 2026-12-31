#include <std_include.hpp>
#include "structureddatadef.hpp"

namespace zonetool::iw4
{
	namespace
	{
		void read_enums(zone_reader32& reader, StructuredDataDef& def)
		{
			const auto enums = reader.read_array(def.enums, 3, def.enumCount);
			for (auto i = 0; enums && i < def.enumCount; i++)
			{
				const auto entries = reader.read_array(enums[i].entries, 3, enums[i].entryCount);
				for (auto j = 0; entries && j < enums[i].entryCount; j++)
				{
					reader.read_string(entries[j].string);
				}
			}
		}

		void read_structs(zone_reader32& reader, StructuredDataDef& def)
		{
			const auto structs = reader.read_array(def.structs, 3, def.structCount);
			for (auto i = 0; structs && i < def.structCount; i++)
			{
				const auto properties = reader.read_array(structs[i].properties, 3, structs[i].propertyCount);
				for (auto j = 0; properties && j < structs[i].propertyCount; j++)
				{
					reader.read_string(properties[j].name);
				}
			}
		}
	}

	void structured_data_def::read(zone_reader32& reader, StructuredDataDefSet* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		const auto defs = reader.read_array(asset->defs, 3, asset->defCount);
		for (auto i = 0u; defs && i < asset->defCount; i++)
		{
			read_enums(reader, defs[i]);
			read_structs(reader, defs[i]);
			reader.read_array(defs[i].indexedArrays, 3, defs[i].indexedArrayCount);
			reader.read_array(defs[i].enumedArrays, 3, defs[i].enumedArrayCount);
		}
		reader.pop_stream();
	}
}
