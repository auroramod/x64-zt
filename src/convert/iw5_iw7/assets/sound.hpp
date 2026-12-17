#pragma once
#include "../include.hpp"

#include <set>
#include <unordered_set>

namespace zonetool::iw5::converter::iw7
{
	namespace sound
	{
		struct source_alias
		{
			std::string alias_name;
			std::string secondary_alias_name;
			std::string subtitle;
			std::string asset_file;
			float vol_min = 1.0f;
			float vol_max = 1.0f;
			float pitch_min = 1.0f;
			float pitch_max = 1.0f;
			float dist_min = 50.0f;
			float dist_max = 1000.0f;
			float probability = 1.0f;
			bool looping = false;
			bool random_looping = false;
			bool streamed = false;
			bool is_3d = true;
			unsigned int channel = 0;
			std::uint16_t pcm_channels = 0;
			std::uint32_t pcm_rate = 0;
			std::uint16_t pcm_bits = 0;
			std::vector<std::uint8_t> pcm_data;
		};

		void reset();
		void collect(const std::string& alias_name, std::vector<source_alias> entries);
		void collect_iw5(const zonetool::iw5::snd_alias_list_t* asset);
		bool has_alias(const std::string& alias_name);
		std::unordered_set<std::string> dump_bank(const std::string& map, const std::set<std::string>& wanted_aliases);
	}
}
