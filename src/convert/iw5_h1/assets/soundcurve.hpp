#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace soundcurve
	{
		zonetool::h1::SndCurve* convert(SndCurve* asset, utils::memory::allocator& allocator);
		void dump(SndCurve* asset);
	}
}
