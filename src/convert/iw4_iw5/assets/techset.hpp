#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace techset
	{
		void convert_state_bits_entry(const unsigned char* source, unsigned char* target);
		zonetool::iw5::MaterialTechniqueSet* convert(zonetool::iw4::MaterialTechniqueSet* asset, x86::allocator& allocator);
	}
}
