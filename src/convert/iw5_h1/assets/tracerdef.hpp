#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace tracer_def
	{
		zonetool::h1::TracerDef* convert(TracerDef* asset, utils::memory::allocator& allocator);
		void dump(TracerDef* asset);
	}
}
