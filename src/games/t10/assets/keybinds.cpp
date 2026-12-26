#include <std_include.hpp>
#include "keybinds.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void keybinds::walk(Walk walk, Keybinds& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.keyed_string(value10.unknown0);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown18, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown18; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.string(value20.unknown0);
				walk.keyed_string(value20.unknown18);
			}
		}
		walk.array(asset.unknown30, asset.unknown28, 1);
		walk.keyed_string(asset.unknown40);
		walk.keyed_string(asset.unknown48);
		walk.keyed_string(asset.unknown50);
		walk.keyed_string(asset.unknown58);
		walk.keyed_string(asset.unknown60);
		walk.keyed_string(asset.unknown68);
		walk.keyed_string(asset.unknown70);
		walk.keyed_string(asset.unknown78);
	}

	template class walked_asset<keybinds, Keybinds, ASSET_TYPE_KEYBINDS>;
}
