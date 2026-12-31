#pragma once

namespace zonetool::iw9::converter::jup::mapinfo
{
	enum map_info_key : std::uint64_t
	{
		map_info_game_types = 0x38BBA62FC72A6864,
		map_info_image = 0xF2F2C20443A73EAC,
		map_info_map_name = 0xFA52B5700033C38A,
	};

	struct map_info_field
	{
		std::uint64_t key;
		std::uint64_t key_1;
		std::uint8_t type;
		std::uint64_t value;
	};

	void dump(MapInfo* asset);
	void dump_fallback(const std::string& map_name);
}
