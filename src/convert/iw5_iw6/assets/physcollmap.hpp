#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace physcollmap
	{
		zonetool::iw6::PhysCollmap* convert(PhysCollmap* asset, utils::memory::allocator& allocator);
		void dump(PhysCollmap* asset);
	}
}
