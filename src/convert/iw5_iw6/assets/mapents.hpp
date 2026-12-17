#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace mapents
	{
		zonetool::iw6::MapEnts* convert(MapEnts* asset, utils::memory::allocator& allocator);
		void dump(MapEnts* asset);
	}
}
