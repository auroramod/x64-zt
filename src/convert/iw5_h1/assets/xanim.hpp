#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace xanim
	{
		zonetool::h1::XAnimParts* convert(XAnimParts* asset, utils::memory::allocator& allocator);
		void dump(XAnimParts* asset);
	}
}
