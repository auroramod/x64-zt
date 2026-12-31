#include <std_include.hpp>
#include "cinematicmotion.hpp"

namespace zonetool::t10
{
	namespace
	{
		template <typename Walk>
		void walk_shake(Walk& walk, CinematicShakeDef& shake)
		{
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, shake.moveSpeedModifiers.nonLinearMap);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, shake.viewSpeedModifiers.nonLinearMap);
		}
	}

	template <typename Walk>
	void cinematic_motion::walk(Walk walk, CinematicMotionDef& asset)
	{
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown8);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown48);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknownB8);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknownF8);
		walk_keyed_curve(walk, asset.unknown378);
		walk.asset(ASSET_TYPE_IMPULSEMOTION, asset.unknown398);
	}

	template <typename Walk>
	void moving_platform::walk(Walk walk, MovingPlatform& asset) // sub_288A6E0
	{
		walk.asset(ASSET_TYPE_CINEMATIC_MOTION, asset.motion);
	}

	template class walked_asset<cinematic_motion, CinematicMotionDef, ASSET_TYPE_CINEMATIC_MOTION>;
	template class walked_asset<moving_platform, MovingPlatform, ASSET_TYPE_MOVINGPLATFORM>;
}
