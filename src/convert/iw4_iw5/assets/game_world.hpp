#pragma once
#include "../include.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace game_world
	{
		zonetool::iw5::GlassWorld* convert(zonetool::iw4::GameWorldMp* asset, x86::allocator& allocator);
	}
}
