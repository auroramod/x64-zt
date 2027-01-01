#include <std_include.hpp>
#include "suit.hpp"

namespace zonetool::iw9
{
	template <typename Walk>
	void suit_def::walk(Walk walk, SuitDef& asset)
	{
		walk.asset(ASSET_TYPE_CAMERA, asset.cam_helmetCam);
		for (auto& anim_package : asset.animPackages)
		{
			walk.asset(ASSET_TYPE_SUITANIMPACKAGE, anim_package);
		}
		walk.asset(ASSET_TYPE_AI_ASM, asset.asmAsset);
		walk.asset(ASSET_TYPE_AI_ANIM_SET, asset.animsetAsset);
		walk.asset(ASSET_TYPE_SCRIPTABLE, asset.scriptableDef);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknownRumble3B0);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknownRumble3C8);
		walk.asset(ASSET_TYPE_RUMBLE, asset.landing_rumbleLowHeight);
		walk.asset(ASSET_TYPE_RUMBLE, asset.landing_rumbleMediumHeight);
		walk.asset(ASSET_TYPE_RUMBLE, asset.landing_rumbleHighHeight);
		walk.asset(ASSET_TYPE_RUMBLE, asset.landing_rumbleExtremeHeight);
		walk.asset(ASSET_TYPE_RUMBLE, asset.footstep_rumble);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_slide);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_creep_left);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_creep_right);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_walk_left);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_walk_right);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_run_left);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_run_right);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_sprint_left);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepvfx_sprint_right);
		for (auto& effect : asset.effects)
		{
			walk.asset(ASSET_TYPE_VFX, effect);
		}
		for (auto& effect : asset.effectList)
		{
			walk.asset(ASSET_TYPE_VFX, effect.effect);
		}
		walk.asset(ASSET_TYPE_CINEMATIC_MOTION, asset.unknownCinematicMotion518);
		for (auto& model : asset.models)
		{
			walk.asset(ASSET_TYPE_XMODEL, model);
		}
		walk.asset(ASSET_TYPE_CINEMATIC_MOTION, asset.skydive_freefallCinematicMotion);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallLookHorizForceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallStickHorizForceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallLookHorizDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallStickHorizDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallLookVertDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallStickVertDragIncreaseGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallStickVertDragReductionGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallTurnMultiplierGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_freefallTurnMultiplierPitchGraph);
		walk.asset(ASSET_TYPE_CINEMATIC_MOTION, asset.skydive_canopyCinematicMotion);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyLookHorizForceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyStickHorizForceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyLookHorizDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyStickHorizDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyLookVertDragGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyStickVertDragIncreaseGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyStickVertDragReductionGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyTurnMultiplierGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_canopyTurnMultiplierPitchGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_wmAnimFreefallLeftStickXToRollGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_wmAnimFreefallRightStickXToRollGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camFreefallPitchToDistanceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camFreefallPitchToForwardOffsetGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camParachutePitchToDistanceGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camParachutePitchToForwardOffsetGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camParachutePitchToModelPitchForwardOffsetGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camParachutePitchToModelRollSideOffsetGraph);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.skydive_camParachutePitchToModelRollUpOffsetGraph);
		walk.asset(ASSET_TYPE_CINEMATIC_MOTION, asset.unknownCinematicMotion8C8);
		walk.asset(ASSET_TYPE_XMODEL, asset.skydive_parachuteViewModel);
		walk.asset(ASSET_TYPE_XMODEL, asset.skydive_parachuteWorldModel);
		for (auto& curve : asset.curves)
		{
			walk.asset(ASSET_TYPE_CURVE, curve);
		}
	}

	template class walked_asset<suit_def, SuitDef, ASSET_TYPE_SUIT>;
}
