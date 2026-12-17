#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace xmodel
	{
		zonetool::h1::XModel* convert(XModel* asset, utils::memory::allocator& allocator);
		void dump(XModel* asset);
	}
}
