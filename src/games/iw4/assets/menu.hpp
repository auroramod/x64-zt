#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class menu
	{
	public:
		static void read(zone_reader32& reader, menuDef_t* asset);
	};

	class menu_list
	{
	public:
		static void read(zone_reader32& reader, MenuList* asset);
	};
}
