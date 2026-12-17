#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace xmodel
	{
		zonetool::iw6::XModel* convert(XModel* asset, utils::memory::allocator& allocator);
		void dump(XModel* asset);
	}
}
