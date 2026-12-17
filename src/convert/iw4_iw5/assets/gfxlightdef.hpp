#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace gfxlightdef
	{
		zonetool::iw5::GfxLightDef* convert(zonetool::iw4::GfxLightDef* asset, x86::allocator& allocator);
	}
}
