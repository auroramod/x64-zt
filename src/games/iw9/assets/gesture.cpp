#include <std_include.hpp>
#include "gesture.hpp"

namespace zonetool::iw9
{
	template <typename Walk>
	void gesture::walk(Walk walk, Gesture& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_XANIMPARTS, asset.anims, 41);
		walk.array(asset.unknown88.unknown8, asset.unknown88.numUnknown8, 3);
		walk.array(asset.unknown88.unknown10, asset.unknown88.numUnknown10, 3);
	}

	template class walked_asset<gesture, Gesture, ASSET_TYPE_GESTURE>;
}
