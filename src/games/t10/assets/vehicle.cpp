#include <std_include.hpp>
#include "vehicle.hpp"

namespace zonetool::t10
{
	namespace
	{
		template <typename Walk>
		void walk_lean(Walk& walk, VehicleLeanDef& lean)
		{
			for (auto& set : lean.curveSets)
			{
				walk.asset(ASSET_TYPE_CURVE, set.unknown0);
				walk.asset(ASSET_TYPE_CURVE, set.unknown10);
				walk.asset(ASSET_TYPE_CURVE, set.unknown20);
				walk.asset(ASSET_TYPE_CURVE, set.unknown30);
				walk.asset(ASSET_TYPE_VEHLEANOUTANIMCURVESET, set.leanOutAnimCurveSet);
			}

			walk.asset(ASSET_TYPE_CINEMATIC_MOTION, lean.unknown780);
			for (auto& motion : lean.unknown788)
			{
				walk.asset(ASSET_TYPE_CINEMATIC_MOTION, motion);
			}
		}

		template <typename Walk>
		void walk_blueprints(Walk& walk, VehicleBlueprintList& list)
		{
			if (const auto slots = walk.array(list.slots, list.slotCount, 7))
			{
				for (auto i = 0u; i < list.slotCount; i++)
				{
					walk.script_string(slots[i].unknown0);
					walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, slots[i].compositeModel);
					walk.asset(ASSET_TYPE_SCRIPTABLEVARIANT, slots[i].scriptableVariant);
					walk.asset(ASSET_TYPE_VEHICLEBLUEPRINT, slots[i].blueprint);
				}
			}

			walk.array(list.unknown8, list.slotCount, 3);
			walk.asset(ASSET_TYPE_SCRIPTABLEVARIANT, list.scriptableVariant);
		}

		template <typename Walk>
		void walk_surface_curves(Walk& walk, VehicleSurfaceCurves& curves)
		{
			walk.string(curves.unknown8);
			for (auto& curve : curves.curves)
			{
				walk.asset(ASSET_TYPE_CURVE, curve);
			}

			walk.asset(ASSET_TYPE_CURVE, curves.unknown60);
			walk.asset(ASSET_TYPE_CURVE, curves.unknown78);
		}

		template <typename Walk>
		void walk_handling(Walk& walk, VehicleHandlingDef& handling)
		{
			walk_keyed_curve(walk, handling.unknownF8);
			walk_keyed_curve(walk, handling.unknown118);
			walk_keyed_curve(walk, handling.unknown228);
			for (auto& trick : handling.tricks)
			{
				walk.asset(ASSET_TYPE_VEHICLETRICK, trick);
			}

			walk_keyed_curve(walk, handling.unknown368);
			for (auto& curve : handling.unknown3C0)
			{
				walk_keyed_curve(walk, curve);
			}

			for (auto& curve : handling.unknown6D0)
			{
				walk_keyed_curve(walk, curve);
			}

			for (auto& curve : handling.unknown870)
			{
				walk_keyed_curve(walk, curve);
			}
		}

		template <typename Walk>
		void walk_effects(Walk& walk, VehicleEffects& effects)
		{
			walk.asset(ASSET_TYPE_VFX, effects.unknown0);
			walk.asset(ASSET_TYPE_VFX, effects.unknown8);
			walk.string(effects.unknown10);
			walk.string(effects.unknown18);
			for (auto& slot : effects.fxSlots)
			{
				walk.asset(ASSET_TYPE_VFX, slot.fx);
			}

			for (const auto i : { 0, 1, 14, 15, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 }) // sub_28B3170 order
			{
				walk.asset(ASSET_TYPE_FOOTSTEP_VFX, effects.footsteps[i].footstep);
			}

			for (const auto i : { 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 8, 9 }) // sub_28B3170 order
			{
				for (auto& fx : effects.fxSets[i].fx)
				{
					walk.asset(ASSET_TYPE_VFX, fx);
				}
			}

			walk.asset(ASSET_TYPE_VFX, effects.unknown3C8);
			walk.asset(ASSET_TYPE_VFX, effects.unknown3D0);
			walk.asset(ASSET_TYPE_VECTORFIELD, effects.vectorField);
			walk_keyed_curve(walk, effects.unknown498);
			walk_keyed_curve(walk, effects.unknown4A8);
		}

		template <typename Walk>
		void walk_audio(Walk& walk, VehicleAudio& audio)
		{
			for (auto& bank : audio.soundBanks)
			{
				walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, bank);
			}

			if (const auto list = walk.array(audio.soundBankList, 1, 7))
			{
				if (const auto entries = walk.array(list->entries, list->entryCount, 7))
				{
					for (auto i = 0u; i < list->entryCount; i++)
					{
						walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, entries[i].soundBank);
					}
				}
			}

			walk.asset(ASSET_TYPE_SOUNDBANKPACKAGE, audio.soundBankPackage);
			for (auto& package : audio.weatherPrecipitationSfxPackages)
			{
				walk.asset(ASSET_TYPE_WEATHERPRECIPITATIONSFXPACKAGE, package);
			}

			walk.array(audio.unknownC0, audio.unknownC0Count, 3);
			walk.asset(ASSET_TYPE_MATERIALSFXTABLE, audio.materialSfxTable);
			walk.asset(ASSET_TYPE_FOLIAGESFXTABLE, audio.foliageSfxTable);
			walk.string(audio.unknown8E8);
			walk.string(audio.unknown8F0);
		}
	}

	template <typename Walk>
	void vehicle::walk(Walk walk, VehicleDef& asset)
	{
		walk.string(asset.unknown8);
		walk.string(asset.unknown10);
		walk.script_string(asset.unknown38);
		walk.string(asset.unknown70);
		walk.asset(ASSET_TYPE_TRIGGEREFFECT, asset.triggerEffect);
		walk.asset(ASSET_TYPE_SKELETONCONSTRAINTS, asset.skeletonConstraints);
		for (auto& constraints : asset.skeletonConstraintsList)
		{
			walk.asset(ASSET_TYPE_SKELETONCONSTRAINTS, constraints);
		}

		walk_lean(walk, asset.lean);

		if (asset.modelType == 2)
		{
			walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, asset.compositeModel);
		}
		else if (asset.modelType == 1)
		{
			walk.asset(ASSET_TYPE_XMODEL, asset.model);
		}

		walk.asset(ASSET_TYPE_VEHICLETUNABLES, asset.tunables);
		walk.asset(ASSET_TYPE_PHYSICSASSET, asset.physicsAsset);
		walk.asset(ASSET_TYPE_MOVINGPLATFORM, asset.movingPlatform);
		walk_blueprints(walk, asset.blueprints);
		walk_surface_curves(walk, asset.surfaceCurves);
		walk_handling(walk, asset.handling);
		walk_keyed_curve(walk, asset.unknown1CF8);
		for (auto& camera : asset.cameras)
		{
			walk.asset(ASSET_TYPE_CAMERA, camera);
		}

		for (auto& seat : asset.seats.seats)
		{
			walk.string(seat.unknown0);
			walk.asset(ASSET_TYPE_WEAPON, seat.weapon);
			walk.asset(ASSET_TYPE_CAMERA, seat.camera);
		}

		walk_effects(walk, asset.effects);
		walk_audio(walk, asset.audio);
		walk.asset(ASSET_TYPE_VFX, asset.unknown30A0);
		walk.asset(ASSET_TYPE_VFX, asset.unknown30A8);

		for (auto& image : asset.images.images)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}

		walk.string(asset.images.unknown38);
		walk.string(asset.images.unknown48);
		walk.asset(ASSET_TYPE_AIOBSTACLE, asset.aiObstacle);
		walk.array(asset.unknown3128.entries, asset.unknown3128.entryCount, 0);
		for (auto& vehicle : asset.unknown3138)
		{
			walk.asset(ASSET_TYPE_VEHICLE, vehicle);
		}

		walk_bundle_data(walk, asset.scriptBundleData); // sub_289B350
	}

	template <typename Walk>
	void vehicle_trick::walk(Walk walk, VehicleTrick& asset) // sub_28B2C10
	{
		walk.script_string(asset.unknownD0);

		const auto set_count = asset.curves.type == 1 ? 3u : asset.curves.type == 0 ? 1u : 0u;
		for (auto i = 0u; i < set_count; i++)
		{
			for (auto& curve : asset.curves.sets[i].curves)
			{
				walk.asset(ASSET_TYPE_XANIMCURVE, curve);
			}
		}

		walk.asset(ASSET_TYPE_CURVE, asset.unknown10);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown20);
		walk.asset(ASSET_TYPE_VFX, asset.fx);
	}

	template <typename Walk>
	void skeleton_constraints::walk(Walk walk, SkeletonConstraints& asset)
	{
		walk.array(asset.constraints, asset.constraintCount, 3);
	}

	template <typename Walk>
	void trigger_effect::walk(Walk, TriggerEffect&)
	{
	}

	template class walked_asset<vehicle, VehicleDef, ASSET_TYPE_VEHICLE>;
	template class walked_asset<vehicle_trick, VehicleTrick, ASSET_TYPE_VEHICLETRICK>;
	template class walked_asset<skeleton_constraints, SkeletonConstraints, ASSET_TYPE_SKELETONCONSTRAINTS>;
	template class walked_asset<trigger_effect, TriggerEffect, ASSET_TYPE_TRIGGEREFFECT>;

	template <typename Walk>
	void vehicle_tunables::walk(Walk walk, VehicleTunables& asset)
	{
		walk.asset(ASSET_TYPE_VEHICLETUNABLES, asset.unknown8);
		walk.asset(ASSET_TYPE_VEHICLETUNABLES, asset.unknown10);
		walk.asset(ASSET_TYPE_CAMERA, asset.camera);
		walk_keyed_curve(walk, asset.curve50);
		walk_keyed_curve(walk, asset.curve68);
		walk_keyed_curve(walk, asset.curve80);
		walk_keyed_curve(walk, asset.curve260);
	}

	template class walked_asset<vehicle_tunables, VehicleTunables, ASSET_TYPE_VEHICLETUNABLES>;
}
