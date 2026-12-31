#pragma once

namespace zonetool::jup::converter::t10::netconststrings
{
	void dump(NetConstStrings* asset);
	void add_level_name(zonetool::t10::NetConstStringType type, const std::string& name);
	void dump_level_tables();
}
