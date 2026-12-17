#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace physpreset
	{
		zonetool::iw5::PhysPreset* convert(zonetool::iw4::PhysPreset* asset, x86::allocator& allocator);
	}
}
