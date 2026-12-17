#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace fxworld
	{
		zonetool::iw5::FxWorld* convert(zonetool::iw4::FxWorld* asset, x86::allocator& allocator);
	}
}
