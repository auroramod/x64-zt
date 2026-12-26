#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace water
	{
		zonetool::iw6::water_t* convert(const water_t* asset, utils::memory::allocator& allocator);
		void dump_images(const zonetool::iw6::water_t* asset);
	}
}
