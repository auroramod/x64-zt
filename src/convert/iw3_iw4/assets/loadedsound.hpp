#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace loadedsound
	{
		zonetool::iw4::LoadedSound* convert(zonetool::iw3::LoadedSound* asset, x86::allocator& allocator);
	}
}
