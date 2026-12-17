#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace sound
	{
		zonetool::iw5::LoadedSound* convert(zonetool::iw4::LoadedSound* asset, x86::allocator& allocator);
		zonetool::iw5::SndCurve* convert(zonetool::iw4::SndCurve* asset, x86::allocator& allocator);
		zonetool::iw5::snd_alias_list_t* convert(zonetool::iw4::snd_alias_list_t* asset, x86::allocator& allocator);
	}
}
