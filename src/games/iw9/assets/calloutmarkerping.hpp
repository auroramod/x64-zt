#pragma once
#include "../iw9.hpp"

namespace zonetool::iw9
{
	class callout_marker_ping : public walked_asset<callout_marker_ping, CalloutMarkerPing, ASSET_TYPE_CALLOUTMARKERPING>
	{
	public:
		static constexpr auto folder = "calloutmarkerping";
		static constexpr auto extension = ".calloutmarkerpingb";

		template <typename Walk>
		static void walk(Walk walk, CalloutMarkerPing& asset);
	};

	extern template class walked_asset<callout_marker_ping, CalloutMarkerPing, ASSET_TYPE_CALLOUTMARKERPING>;

	class callout_marker_ping_wheel : public walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>
	{
	public:
		static constexpr auto folder = "calloutmarkerpingwheel";
		static constexpr auto extension = ".calloutmarkerpingwheelb";

		template <typename Walk>
		static void walk(Walk walk, CalloutMarkerPingWheel& asset);
	};

	extern template class walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>;

	class callout_marker_ping_metadata : public walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>
	{
	public:
		static constexpr auto folder = "calloutmarkerpingmetadata";
		static constexpr auto extension = ".calloutmarkerpingmetadatab";

		template <typename Walk>
		static void walk(Walk walk, CalloutMarkerPingMetadata& asset);
	};

	extern template class walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>;
}
