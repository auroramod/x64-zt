#pragma once
#include "../include.hpp"
#include <iw7/common/level_builder.hpp>

#include <set>
#include <unordered_set>

namespace zonetool::iw5::converter::iw7
{
	namespace level
	{
		struct animated_models_port
		{
			std::vector<std::string> anims;
			std::string precache;
			std::string function;
		};

		struct map_sounds_port
		{
			std::set<std::string> aliases;
			std::string precache;
			std::string function;
		};

		using zonetool::iw7::level_builder::dump_net_const_strings;
		using zonetool::iw7::level_builder::dump_empty_glass_world;
		using zonetool::iw7::level_builder::dump_empty_fx_world;
		using zonetool::iw7::level_builder::dump_script;
		using zonetool::iw7::level_builder::dump_vision;

		std::string port_fx(const std::string& fx_source, const std::string& createfx_source);
		animated_models_port port_animated_models(const std::unordered_map<std::string, std::string>& script_sources,
			const std::unordered_set<std::string>& available_sounds = {});
		map_sounds_port port_map_sounds(const std::string& createfx_source,
			const std::unordered_set<std::string>& available_sounds = {});
	}
}
