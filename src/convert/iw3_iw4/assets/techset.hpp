#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace techset
	{
		bool uses_sun(const zonetool::iw3::MaterialTechnique* asset);
		void convert_state_bits_entry(const unsigned char* source, unsigned char* target);
		zonetool::iw4::MaterialTechniqueSet* convert(zonetool::iw3::MaterialTechniqueSet* asset, x86::allocator& allocator);
	}
}
