#pragma once
#include "../level.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		struct model_anim
		{
			std::string model;
			std::string key;
			std::string anim;
		};

		std::string convert_main(const std::string& map, const std::string& source, bool has_barrel_script, bool has_pipe_script,
			const common_scripts& common, script_assets& assets);
		std::vector<model_anim> read_model_anims(const std::map<std::string, std::string>& scripts);
		std::string write_precache(const std::string& map, const map_sources& sources, const std::vector<model_anim>& anims, const std::set<std::string>& converted_types);
	}
}
