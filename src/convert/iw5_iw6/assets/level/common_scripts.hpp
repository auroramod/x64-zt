#pragma once
#include "../level.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		std::string effect_name(const std::string& name);
		bool dump_barrels(const std::string& source, const common_scripts& common, script_assets& assets);
		bool dump_pipes(const common_scripts& common, script_assets& assets);
		std::set<std::string> dump_destructibles(const std::set<std::string>& types, const common_scripts& common, script_assets& assets);
	}
}
