#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace physpreset
	{
		zonetool::iw4::PhysPreset* convert(zonetool::iw3::PhysPreset* asset, x86::allocator& allocator);
	}
}
