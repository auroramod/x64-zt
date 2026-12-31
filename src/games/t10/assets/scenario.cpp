#include <std_include.hpp>
#include "scenario.hpp"

namespace zonetool::t10
{
	template <typename Walk>
	void scenario::walk(Walk walk, Scenario& asset)
	{
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown8, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown8; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.keyed_string(value20.unknown8);
				walk.keyed_string(value20.unknown20);
				walk.array(value20.unknown30, value20.unknown28, 3);
				walk.keyed_string(value20.unknown38);
				walk.keyed_string(value20.unknown40);
			}
		}
		if (const auto values28 = walk.array(asset.unknown28, asset.unknownC, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknownC; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				walk.keyed_string(value28.unknown8);
				walk.keyed_string(value28.unknown10);
				walk.array(value28.unknown20, value28.unknown18, 7);
				walk.keyed_string(value28.unknown28);
				walk.array(value28.unknown38, value28.unknown30, 7);
			}
		}
		walk.array(asset.unknown30, asset.unknown10, 7);
		if (const auto values38 = walk.keyed(asset.unknown38, asset.unknown14, 7))
		{
			for (auto i38 = 0u; i38 < asset.unknown14; i38++)
			{
				auto& value38 = asset.unknown38[i38];
				walk.keyed_string(value38.unknown8);
				walk.keyed_string(value38.unknown18);
			}
		}
		if (const auto values40 = walk.keyed(asset.unknown40, asset.unknown18, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown18; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				if (const auto values10_1 = walk.keyed(value40.unknown10, value40.unknown8, 7))
				{
					for (auto i10_1 = 0u; i10_1 < value40.unknown8; i10_1++)
					{
						auto& value10_1 = value40.unknown10[i10_1];
						walk.keyed_string(value10_1.unknown0);
						walk.keyed_string(value10_1.unknown8);
					}
				}
			}
		}
	}

	template class walked_asset<scenario, Scenario, ASSET_TYPE_SCENARIO>;
}
