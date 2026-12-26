#pragma once
#include "script_text.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		struct fog_set
		{
			std::string name;
			script_text::value_list values;
		};

		std::vector<fog_set> read_fog_sets(const std::string& source);
		std::optional<fog_set> read_exp_fog(const std::string& map, const std::string& source);
		std::string write_fog(const std::vector<fog_set>& sets);
	}
}
