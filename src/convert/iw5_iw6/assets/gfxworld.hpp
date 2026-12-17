#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace gfxworld
	{
		zonetool::iw6::GfxWorld* convert(GfxWorld* asset, utils::memory::allocator& allocator);
		void dump(GfxWorld* asset);
	}
}
