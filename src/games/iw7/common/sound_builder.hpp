#pragma once

#include "level_builder.hpp"
#include "../assets/sound_globals.hpp"

#include <algorithm>

namespace zonetool::iw7
{
	namespace sound_builder
	{
		struct zone_settings
		{
			std::string name;
			std::string ambience;
			std::string ambient_def;
			std::string mix;
			std::string reverb;
			std::string filter;
			std::string occlusion;
			std::string player_adsr;
		};

		struct reverb_settings
		{
			std::string name;
			std::string room_type;
			float dry_level;
			float wet_level;
			float fade_time;
		};

		struct table_settings
		{
			std::vector<zone_settings> zones;
			std::vector<reverb_settings> reverbs;
		};

		template <typename T, std::size_t Size>
		std::optional<unsigned int> find_index(const std::string_view name, const T(&table)[Size])
		{
			const auto entry = std::ranges::find(table, name);
			return entry == std::end(table) ? std::nullopt : std::optional(static_cast<unsigned int>(entry - std::begin(table)));
		}

		SndAlias make_alias(const char* name);
		void dump_flac(const std::string& name, const std::string& data);
		void dump_bank(const std::string& map, const std::vector<SndAliasList>& aliases, const table_settings& settings,
			const level_builder::stock_map& stock_map);
	}
}
