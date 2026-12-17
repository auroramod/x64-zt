#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace xsurface
	{
		zonetool::iw6::XModelSurfs* convert(XModelSurfs* asset, utils::memory::allocator& allocator);
		void dump(XModelSurfs* asset);
	}
}
