#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace glassworld
	{
		zonetool::iw6::GlassWorld* convert(GlassWorld* asset, utils::memory::allocator& allocator);
		void dump(GlassWorld* asset);
	}
}
