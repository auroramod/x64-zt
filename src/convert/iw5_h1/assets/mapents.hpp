#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace mapents
	{
		zonetool::h1::MapEnts* convert(MapEnts* asset, utils::memory::allocator& allocator);
		void dump(MapEnts* asset);
	}
}
