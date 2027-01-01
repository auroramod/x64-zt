#include <std_include.hpp>

#include "../include.hpp"
#include "physcollmap.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace physcollmap
	{
		zonetool::iw5::PhysCollmap* convert(zonetool::iw4::PhysCollmap* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::PhysCollmap>();

			COPY_POINTER_RAW(name);
			COPY_VALUE(count);
			COPY_POINTER(geoms);
			COPY_ARR(mass);
			COPY_ARR(bounds);

			return new_asset;
		}
	}
}
