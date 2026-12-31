#include <std_include.hpp>
#include "carryobject.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void carry_object::walk(Walk walk, CarryObjectDef& asset)
	{
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown8);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown10);
		walk.asset(ASSET_TYPE_GESTURE, asset.unknown18);
	}

	template class walked_asset<carry_object, CarryObjectDef, ASSET_TYPE_CARRY_OBJECT>;
}
