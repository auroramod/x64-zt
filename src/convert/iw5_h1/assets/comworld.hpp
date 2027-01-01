#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace comworld
	{
		zonetool::h1::ComWorld* convert(ComWorld* asset, utils::memory::allocator& allocator);
		void dump(ComWorld* asset);
	}
}
