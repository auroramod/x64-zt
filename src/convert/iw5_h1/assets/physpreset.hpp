#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace physpreset
	{
		zonetool::h1::PhysPreset* convert(PhysPreset* asset, utils::memory::allocator& allocator);
		void dump(PhysPreset* asset);
	}
}
