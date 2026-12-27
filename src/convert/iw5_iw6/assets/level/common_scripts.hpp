#pragma once
#include "../level.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		std::string effect_name(const std::string& name);
		std::string convert_source(const std::string& source, const common_scripts& common);
		void collect_source_assets(const std::string& source, const common_scripts& common, script_assets& assets);
		void collect_object_assets(const std::set<std::string>& objects, const common_scripts& common, script_assets& assets);
		bool dump_barrels(const std::string& source, const common_scripts& common, script_assets& assets);
		bool dump_pipes(const common_scripts& common, script_assets& assets);
		void dump_destructible_script(const common_scripts& common, script_assets& assets);
		std::set<std::string> dump_destructibles(const std::set<std::string>& types, const common_scripts& common, script_assets& assets);
	}
}
