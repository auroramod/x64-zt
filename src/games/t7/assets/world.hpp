#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class comworld
	{
	public:
		static void read(auto& reader, ComWorld* asset);
	};

	class gameworld
	{
	public:
		static void read(auto& reader, GameWorld* asset);
	};

	class sanim
	{
	public:
		static void read(auto& reader, SAnim* asset);
	};

	class gfxworld
	{
	public:
		static void read(auto& reader, GfxWorld* asset);
	};

	class clipmap
	{
	public:
		static void read(auto& reader, clipMap_t* asset);
	};
}
