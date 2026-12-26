#include <std_include.hpp>

#include "../include.hpp"
#include "game_world.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace game_world
	{
		zonetool::iw4::GameWorldMp* convert(zonetool::iw3::GameWorldMp* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::GameWorldMp>();
			COPY_POINTER_RAW(name);
			new_asset->g_glassData = allocator.allocate<zonetool::iw4::G_GlassData>();
			return new_asset;
		}

		zonetool::iw4::FxWorld* convert_fx_world(zonetool::iw3::GameWorldMp* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::FxWorld>();
			COPY_POINTER_RAW(name);
			new_asset->glassSys.firstFreePiece = 0xFFFF; // no free piece
			return new_asset;
		}
	}
}
