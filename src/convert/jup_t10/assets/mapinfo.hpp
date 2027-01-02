#pragma once

namespace zonetool::jup::converter::t10::mapinfo
{
	enum map_info_key : std::uint64_t
	{
		map_info_game_types = 0x38BBA62FC72A6864,
		map_info_chyron_date = 0x803DD91414313E4C,
		map_info_chyron_location = 0x803DDA1414313FFF,
		map_info_compass = 0xAA6667ECA1A99050,
		map_info_infil_intro = 0xCB39583B71B91019,
		map_info_infil_ending = 0xE899D826BBB1532D,
		map_info_location = 0xB4F0B8988265A820,
		map_info_date = 0xE0F0A9D3477EC8B3,
		map_info_image = 0xF2F2C20443A73EAC,
		map_info_map_name = 0xFA52B5700033C38A,
	};

	struct map_info_field
	{
		std::uint64_t key;
		std::uint64_t key_1;
		unsigned char type;
		std::uint64_t value;
		std::span<const map_info_field> children{};
	};

	void dump(const std::string& map_name, bool fallback = false);
}
