#pragma once

#include "include.hpp"

#include "assets/converted.hpp"
#include "assets/same_layout.hpp"

namespace zonetool::t10::converter::sat
{
	struct csv_table
	{
		std::vector<std::pair<target::XAssetType, std::string>> rows;
		std::unordered_set<std::string> names;
		std::unordered_map<std::string, std::vector<std::string>> dependencies;
	};
}
