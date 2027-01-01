#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace loadedsound
	{
		zonetool::iw6::LoadedSound* convert(LoadedSound* asset, utils::memory::allocator& allocator);
		void dump(LoadedSound* asset);
	}
}
