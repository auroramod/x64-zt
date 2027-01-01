#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace physpreset
	{
		zonetool::iw6::PhysPreset* convert(PhysPreset* asset, utils::memory::allocator& allocator);
		void dump(PhysPreset* asset);
	}
}
