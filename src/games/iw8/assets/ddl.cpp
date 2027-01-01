#include <std_include.hpp>
#include "ddl.hpp"

namespace zonetool::iw8
{
	namespace
	{
		void read_hash_table(zone_reader& reader, DDLHashTable& table)
		{
			reader.read_array(table.list, 3, table.count);
		}

		void read_def(zone_reader& reader, DDLDef* def)
		{
			reader.read_string(def->name);

			if (const auto structs = reader.read_array(def->structList, 7, def->structCount))
			{
				for (auto i = 0; i < def->structCount; i++)
				{
					auto& ddl_struct = structs[i];
					reader.read_string(ddl_struct.name);
					if (const auto members = reader.read_array(ddl_struct.members, 7, ddl_struct.memberCount))
					{
						for (auto j = 0; j < ddl_struct.memberCount; j++)
						{
							reader.read_string(members[j].name);
							reader.read_array(members[j].parent, 0, 1);
						}
					}
					read_hash_table(reader, ddl_struct.hashTableUpper);
					read_hash_table(reader, ddl_struct.hashTableLower);
				}
			}

			if (const auto enums = reader.read_array(def->enumList, 7, def->enumCount))
			{
				for (auto i = 0; i < def->enumCount; i++)
				{
					auto& ddl_enum = enums[i];
					reader.read_string(ddl_enum.name);
					if (const auto members = reader.read_array(ddl_enum.members, 7, ddl_enum.memberCount))
					{
						for (auto j = 0; j < ddl_enum.memberCount; j++)
						{
							reader.read_string(members[j]);
						}
					}
					read_hash_table(reader, ddl_enum.hashTable);
				}
			}

			if (const auto next = reader.read_single(def->next, 7))
			{
				read_def(reader, next);
			}
		}

		void read_def_164(zone_reader& reader, DDLDef_164* def)
		{
			reader.read_string(def->name);

			if (const auto list = reader.read_single(def->structEnumList, 7))
			{
				if (const auto structs = reader.read_array(list->structList, 7, list->structCount))
				{
					for (auto i = 0; i < list->structCount; i++)
					{
						reader.read_stream(structs[i].members, 3, 0x28, structs[i].memberCount);
						read_hash_table(reader, structs[i].hashTableUpper);
						read_hash_table(reader, structs[i].hashTableLower);
					}
				}
				if (const auto enums = reader.read_array(list->enumList, 7, list->enumCount))
				{
					for (auto i = 0; i < list->enumCount; i++)
					{
						reader.read_array(enums[i].members, 1, enums[i].memberCount);
						read_hash_table(reader, enums[i].hashTable);
					}
				}
			}

			if (const auto buf = reader.read_single(def->byteBuffer, 7))
			{
				reader.read_array(buf->data, 15, buf->byteCount);
			}

			if (const auto tbl = reader.read_single(def->stringTable, 7))
			{
				if (const auto strs = reader.read_array(tbl->strings, 7, tbl->stringCount))
				{
					for (auto i = 0; i < tbl->stringCount; i++)
					{
						reader.read_string(strs[i]);
					}
				}
			}

			if (const auto next = reader.read_single(def->next, 7))
			{
				read_def_164(reader, next);
			}
		}
	}

	void ddl_file::read(zone_reader& reader, DDLFile* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		if (is_loading_164())
		{
			auto* def = reinterpret_cast<DDLDef_164*>(asset->ddlDef);
			if (reader.read_single(def, 7))
			{
				read_def_164(reader, def);
			}
			asset->ddlDef = nullptr;
		}
		else if (const auto def = reader.read_single(asset->ddlDef, 7))
		{
			read_def(reader, def);
		}
		reader.pop_stream();
	}
}
