#include <std_include.hpp>
#include "camo.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void camo::walk(Walk walk, Camo& asset)
	{
		walk.script_string(asset.unknown140);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown120);
		walk.asset(ASSET_TYPE_VFX, asset.unknown130);
		walk.asset(ASSET_TYPE_VFX, asset.unknown138);
		walk.asset(ASSET_TYPE_MATERIALANIMATION, asset.unknown128);
	}

	template class walked_asset<camo, Camo, ASSET_TYPE_CAMO>;
}
