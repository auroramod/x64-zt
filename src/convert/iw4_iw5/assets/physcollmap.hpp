#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace physcollmap
	{
		zonetool::iw5::PhysCollmap* convert(zonetool::iw4::PhysCollmap* asset, x86::allocator& allocator);
	}
}
