#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace gfxlightdef
	{
		zonetool::iw4::GfxLightDef* convert(zonetool::iw3::GfxLightDef* asset, x86::allocator& allocator);
	}
}
