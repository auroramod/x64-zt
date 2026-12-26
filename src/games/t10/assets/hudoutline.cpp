#include <std_include.hpp>
#include "hudoutline.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void hud_outline::walk(Walk walk, HudOutlineDef& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown8);
	}

	template class walked_asset<hud_outline, HudOutlineDef, ASSET_TYPE_HUDOUTLINE>;
}
