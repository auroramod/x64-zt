#pragma once
#include "../include.hpp"
#include "mapents.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		struct script_assets
		{
			std::set<std::string> models;
			std::set<std::string> effects;
			std::set<std::string> sounds;
			std::set<std::string> looping_sounds;
			std::set<std::string> anims;
		};

		struct map_sources
		{
			std::map<std::string, std::string> scripts;
			std::map<std::string, std::string> visions;
			std::set<std::string> destructible_types;
			std::set<std::string> animated_models;
			std::set<std::string> entity_anims;
			std::set<std::string> struct_names;
			std::set<std::string> object_names;
			std::set<std::string> object_models;
			script_assets glass_assets;
			bool has_pipes;
		};

		using find_rawfile_text = std::function<std::string(const std::string& name)>;

		struct common_scripts
		{
			std::function<std::string(const std::string& name)> find_source;
			std::function<std::optional<bool>(const std::string& name)> is_looping_sound;
			std::function<void(const script_assets& assets)> dump_assets;
		};

		void collect_entities(const std::vector<mapents::entity>& entities);
		void collect_glass_assets(const script_assets& assets);
		bool collect_rawfile(const std::string& name, const std::string& text);
		void collect_scriptfile(const ScriptFile* asset);
		void finish(const std::string& map, const find_rawfile_text& find_text, const common_scripts& common);
	}
}
