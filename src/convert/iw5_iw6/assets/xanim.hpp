#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace xanim
	{
		zonetool::iw6::XAnimParts* convert(XAnimParts* asset, utils::memory::allocator& allocator);
		void dump(XAnimParts* asset);
	}
}
