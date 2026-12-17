#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace physcollmap
	{
		zonetool::h1::PhysCollmap* convert(PhysCollmap* asset, utils::memory::allocator& allocator);
		void dump(PhysCollmap* asset);
	}
}
