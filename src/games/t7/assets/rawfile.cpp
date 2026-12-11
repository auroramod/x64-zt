#include <std_include.hpp>
#include "rawfile.hpp"

namespace zonetool::t7
{
	void rawfile::read(auto& reader, RawFile* asset)
	{
		reader.read_string(asset->name);
		reader.read_array(asset->buffer, 15, asset->len + 1);
	}

	void script_parse_tree::read(auto& reader, ScriptParseTree* asset)
	{
		reader.read_string(asset->name);
		reader.read_array(asset->buffer, 31, asset->len + 1);
	}
}

namespace zonetool::t7
{
	template void rawfile::read(zone_reader&, RawFile*);
	template void rawfile::read(zone_script_writer&, RawFile*);
	template void script_parse_tree::read(zone_reader&, ScriptParseTree*);
	template void script_parse_tree::read(zone_script_writer&, ScriptParseTree*);
}
