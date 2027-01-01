#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace fxworld
	{
		zonetool::h1::FxWorld* convert(FxWorld* asset, utils::memory::allocator& allocator);
		void dump(FxWorld* asset);
	}
}
