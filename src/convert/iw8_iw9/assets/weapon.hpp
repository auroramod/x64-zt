#pragma once

namespace zonetool::iw8::converter::iw9::weapon
{
	zonetool::iw9::WeaponCompleteDef* convert(const WeaponCompleteDef* asset, utils::memory::allocator& allocator);
	void dump(WeaponCompleteDef* asset);
}
