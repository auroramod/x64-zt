#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace soundcurve
	{
		zonetool::iw4::SndCurve* convert(zonetool::iw3::SndCurve* asset, x86::allocator& allocator);
	}
}
