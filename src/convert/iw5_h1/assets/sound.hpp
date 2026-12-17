#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace sound
	{
		zonetool::h1::snd_alias_list_t* convert(snd_alias_list_t* asset, utils::memory::allocator& allocator,
			const std::function<std::string(const char* filename)>& get_streamed_sound_data);
		void dump(snd_alias_list_t* asset);
	}
}
