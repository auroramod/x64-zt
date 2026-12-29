#pragma once

namespace zonetool::iw8::converter::iw9::mapinfo
{
	enum map_info_column
	{
		loading_image_column = 22,
	};

	struct map_info_field
	{
		std::uint64_t key;
		std::uint64_t key_1;
		std::uint8_t type;
		int column;
		const char* text = nullptr;
	};

	void dump(const std::string& map_name, bool fallback = false);
}
