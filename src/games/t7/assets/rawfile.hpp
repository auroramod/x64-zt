#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class rawfile
	{
	public:
		static void read(auto& reader, RawFile* asset);
	};

	class script_parse_tree
	{
	public:
		static void read(auto& reader, ScriptParseTree* asset);
	};
}
