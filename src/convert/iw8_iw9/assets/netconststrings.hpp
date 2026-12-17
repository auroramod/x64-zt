#pragma once

namespace zonetool::iw8::converter::iw9::netconststrings
{
	void dump(NetConstStrings* asset);
	void add_level_string(std::size_t type, const std::string& string);
	void dump_level_strings();
}
