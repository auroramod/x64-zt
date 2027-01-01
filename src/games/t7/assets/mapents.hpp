#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class map_ents
	{
	public:
		static void read(auto& reader, MapEnts* asset);
	};

	class ttf
	{
	public:
		static void read(auto& reader, TTFDef* asset);
	};
}
