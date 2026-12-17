#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace weaponattachment
	{
		zonetool::h1::WeaponAttachment* convert(WeaponAttachment* asset, utils::memory::allocator& allocator);
		void dump(WeaponAttachment* asset);
	}
}
