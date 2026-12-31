#include <std_include.hpp>
#include "physicsbonegraph.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void physics_bone_graph::walk(Walk walk, PhysicsBoneGraph& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown22, 1);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown26, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown26; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.array(value18.unknown0, value18.unknown10, 7);
			}
		}
	}

	template class walked_asset<physics_bone_graph, PhysicsBoneGraph, ASSET_TYPE_PHYSICSBONEGRAPH>;
}
