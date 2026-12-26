#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace sound
	{
		zonetool::iw4::snd_alias_list_t* convert(zonetool::iw3::snd_alias_list_t* asset, x86::allocator& allocator);
	}
}
