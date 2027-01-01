#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace gfxworld
	{
		zonetool::h1::GfxWorld* convert(GfxWorld* asset, utils::memory::allocator& allocator);
		void dump(GfxWorld* asset);
	}
}
