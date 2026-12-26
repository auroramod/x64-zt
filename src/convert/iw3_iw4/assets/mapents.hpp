#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace mapents
	{
		zonetool::iw4::MapEnts* convert(zonetool::iw3::MapEnts* asset, const zonetool::iw3::clipMap_t* clip_map, x86::allocator& allocator);
	}
}
