#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace clipmap
	{
		zonetool::h1::clipMap_t* convert(clipMap_t* asset, utils::memory::allocator& allocator);
		void dump(clipMap_t* asset);
	}
}
