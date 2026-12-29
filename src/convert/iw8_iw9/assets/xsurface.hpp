#pragma once

namespace zonetool::iw8::converter::iw9::xsurface
{
	std::vector<std::vector<std::array<float, 3>>> read_positions(const XModelSurfs* asset);
	zonetool::iw9::XModelSurfs* convert(const XModelSurfs* asset, utils::memory::allocator& allocator);
	zonetool::iw9::XModelSurfs* reference(const XModelSurfs* asset, utils::memory::allocator& allocator);
	void dump(XModelSurfs* asset);
}
