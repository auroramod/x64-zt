#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace game_world
	{
		zonetool::iw4::GameWorldMp* convert(zonetool::iw3::GameWorldMp* asset, x86::allocator& allocator);
		zonetool::iw4::FxWorld* convert_fx_world(zonetool::iw3::GameWorldMp* asset, x86::allocator& allocator);
	}
}
