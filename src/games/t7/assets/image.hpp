#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class gfx_image
	{
	public:
		static void read(auto& reader, GfxImage* asset);
	};
}
