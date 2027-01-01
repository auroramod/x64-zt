#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace clipmap
	{
		zonetool::iw6::clipMap_t* convert(clipMap_t* asset, utils::memory::allocator& allocator);
		void dump(clipMap_t* asset);
	}
}
