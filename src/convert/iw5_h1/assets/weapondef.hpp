#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace weapondef
	{
		zonetool::h1::WeaponDef* convert(WeaponCompleteDef* asset, utils::memory::allocator& allocator);
		void dump(WeaponCompleteDef* asset);
	}
}
