#pragma once

namespace zonetool::iw8::converter::iw9::animpackage
{
	struct index_range
	{
		unsigned short first;
		unsigned short last;
		unsigned short target_first;
	};

	struct timer_value
	{
		unsigned short index;
		unsigned short value;
	};

	zonetool::iw9::WeaponAnimPackage* convert(const WeaponAnimPackage* asset, utils::memory::allocator& allocator);
	zonetool::iw9::WeaponAnimPackage* reference(const WeaponAnimPackage* asset, utils::memory::allocator& allocator);
	void dump(const WeaponAnimPackage* asset);
}
