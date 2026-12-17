#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace gfxlightdef
	{
		zonetool::iw6::GfxLightDef* convert(GfxLightDef* asset, utils::memory::allocator& allocator);
		void dump(GfxLightDef* asset);
	}
}
