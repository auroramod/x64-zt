#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace xsurface
	{
		zonetool::h1::XModelSurfs* convert(XModelSurfs* asset, utils::memory::allocator& allocator);
		void dump(XModelSurfs* asset);
	}
}
