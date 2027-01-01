#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace gfximage
	{
		zonetool::h1::GfxImage* convert(GfxImage* asset, utils::memory::allocator& allocator);
		void dump(GfxImage* asset);
	}
}
