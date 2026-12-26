#pragma once
#include "script_text.hpp"
#include "../level.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		struct effect
		{
			std::string id;
			std::string name;
		};

		struct createfx_entity
		{
			std::string kind;
			std::string id;
			script_text::value_list values;
		};

		std::vector<effect> read_effects(const std::string& source);
		void add_global_effects(const common_scripts& common, const find_rawfile_text& find_text, const std::set<std::string>& struct_names,
			std::vector<effect>& effects, script_assets& assets);
		std::string write_effects(const std::vector<effect>& effects);
		std::vector<createfx_entity> read_createfx(const std::string& map, const std::string& source);
		std::string write_createfx(const std::vector<createfx_entity>& entities);
	}
}
