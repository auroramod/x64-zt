#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace comworld
	{
		zonetool::iw6::ComWorld* convert(ComWorld* asset, utils::memory::allocator& allocator);
		void dump(ComWorld* asset);
	}
}
