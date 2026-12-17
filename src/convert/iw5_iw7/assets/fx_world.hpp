#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw7
{
	namespace fx_world
	{
		zonetool::iw7::FxWorld* convert(zonetool::iw5::FxWorld* asset, utils::memory::allocator& allocator);
		void dump(zonetool::iw5::FxWorld* asset);
	}
}
