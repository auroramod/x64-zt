#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace script
	{
		std::uint32_t token_id(const std::string& name);
		bool is_engine_function(const std::string& name);
		std::string source_name(const char* name);
		std::string asset_name(const std::string& name);
		std::string decompile(const ScriptFile* asset);
		std::string strip_comments(const std::string& source);
		void dump(const std::string& name, const std::string& source);
	}
}
