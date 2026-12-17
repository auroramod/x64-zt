#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace gfximage
	{
		zonetool::iw6::GfxImage* convert(GfxImage* asset, utils::memory::allocator& allocator);
		void dump(GfxImage* asset);
	}
}
