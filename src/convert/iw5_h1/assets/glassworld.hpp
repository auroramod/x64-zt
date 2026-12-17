#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace glassworld
	{
		zonetool::h1::GlassWorld* convert(GlassWorld* asset, utils::memory::allocator& allocator);
		void dump(GlassWorld* asset);
	}
}
