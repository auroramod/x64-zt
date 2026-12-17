#include <std_include.hpp>
#include "calloutmarkerping.hpp"

namespace zonetool::iw9
{
	template <typename Walk>
	void callout_marker_ping::walk(Walk walk, CalloutMarkerPing& asset)
	{
		walk.string(asset.unknown8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.string(asset.unknown50);
		walk.array(asset.unknown60, asset.numUnknown60, 7);
	}

	template class walked_asset<callout_marker_ping, CalloutMarkerPing, ASSET_TYPE_CALLOUTMARKERPING>;

	template <typename Walk>
	void callout_marker_ping_wheel::walk(Walk walk, CalloutMarkerPingWheel& asset)
	{
		for (auto& ping : asset.pings)
		{
			walk.asset(ASSET_TYPE_CALLOUTMARKERPING, ping);
		}
	}

	template class walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>;
}
