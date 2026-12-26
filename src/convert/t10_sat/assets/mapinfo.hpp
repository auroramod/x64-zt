#pragma once

#include "../include.hpp"
#include "shared_assets.hpp"

namespace zonetool::t10::converter::sat::mapinfo
{
	enum map_info_key : std::uint64_t
	{
		map_info_influencers = 0x79A03A7FF158062F,
		map_info_influencer_list = 0xF14F199A80750AA4,
		map_info_influencer_name = 0xF5D12C42C5744878,
		map_info_map_name = 0x463F197B21CDAC14,
		map_info_loading_movie = 0x606AA488D5AFBE54,
	};

	struct map_info_field
	{
		std::uint64_t key;
		std::uint64_t key_1;
		unsigned char type;
		std::uint64_t value;
		const char* string;
	};

	void dump(MapInfo* asset);
	void dump_missing(const std::string& zone_name, const shared_assets::dump_function& dump_asset);
}
