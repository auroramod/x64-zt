#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace soundcurve
	{
		zonetool::iw6::SndCurve* convert(SndCurve* asset, utils::memory::allocator& allocator);
		void dump(SndCurve* asset);
	}
}
