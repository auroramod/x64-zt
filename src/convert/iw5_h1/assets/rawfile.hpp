#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace rawfile
	{
		struct fog_set
		{
			std::string name;
			std::vector<std::pair<std::string, std::string>> values;
		};

		using find_rawfile_text = std::function<std::string(const std::string& name)>;

		void dump(const std::string& name, const std::string& text);
		void finish(const find_rawfile_text& find_text);
		void dump_destructible_scripts(const find_rawfile_text& find_text);
	}
}
