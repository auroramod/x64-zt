#include <std_include.hpp>
#include "weapon.hpp"

namespace zonetool::iw9
{
	namespace
	{
		template <typename Walk>
		void walk_vfx(Walk& walk, FxCombinedDef& effect)
		{
			walk.asset(ASSET_TYPE_VFX, effect.particleSystemDef);
		}

		template <typename Walk>
		void walk_tunables(Walk& walk, WeaponAttachmentTunables& tunables)
		{
			walk.array(tunables.unknown0, 1, 3);
			walk.array(tunables.unknown8, 1, 3);
			walk.array(tunables.unknown10, 1, 3);
			walk.array(tunables.unknown18, 1, 3);
			walk.array(tunables.unknown20, 1, 3);
			walk.array(tunables.unknown28, 1, 3);
			walk.array(tunables.unknown30, 1, 3);
			walk.array(tunables.unknown38, 1, 3);
			walk.array(tunables.unknown40, 1, 3);
			walk.array(tunables.unknown48, 1, 3);
			walk.array(tunables.unknown50, 1, 3);
			walk.array(tunables.unknown58, 1, 3);
			walk.array(tunables.unknown60, 1, 3);
			walk.array(tunables.unknown68, 1, 3);
			walk.array(tunables.unknown70, 1, 3);
			walk.array(tunables.unknown78, 1, 3);
			walk.array(tunables.unknown80, 1, 3);
			walk.array(tunables.unknown88, 1, 3);
			walk.array(tunables.unknown90, 1, 3);
			walk.array(tunables.unknown98, 1, 3);
			walk.array(tunables.unknownA0, 1, 3);
			walk.array(tunables.unknownA8, 1, 3);
			walk.array(tunables.unknownB0, 1, 3);
			walk.array(tunables.unknownB8, 1, 3);
			walk.array(tunables.unknownC0, 1, 3);
			walk.array(tunables.unknownC8, 1, 3);
			for (auto& entry : tunables.unknownD0)
			{
				walk.array(entry, 1, 3);
			}
		}

		template <typename Walk>
		void walk_overlay(Walk& walk, ADSOverlay& overlay)
		{
			walk.asset(ASSET_TYPE_MATERIAL, overlay.shaderMat);
			walk.asset(ASSET_TYPE_MATERIAL, overlay.shaderLowResMat);
			walk.asset(ASSET_TYPE_MATERIAL, overlay.shaderEMPMat);
			walk.asset(ASSET_TYPE_MATERIAL, overlay.shaderEMPLowResMat);
			walk.asset(ASSET_TYPE_IMAGE, overlay.shaderImg);
			walk.asset(ASSET_TYPE_IMAGE, overlay.shaderLowResImg);
			walk.asset(ASSET_TYPE_IMAGE, overlay.shaderEMPImg);
			walk.asset(ASSET_TYPE_IMAGE, overlay.shaderEMPLowResImg);
			walk.string(overlay.visionSetName);
		}

		template <typename Walk>
		void walk_attachment_slots(Walk& walk, WeaponAttachmentSlot* slots)
		{
			for (auto i = 0; i < 15; i++)
			{
				walk_asset_array(walk, ASSET_TYPE_ATTACHMENT, slots[i].attachments, slots[i].numAttachments);
			}
		}

		template <typename Walk>
		void walk_script_string_maps(Walk& walk, WeaponScriptStringMap*& field, const unsigned int count, const bool read_unknown4)
		{
			if (const auto maps = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					if (read_unknown4)
					{
						walk.script_string(maps[i].unknown4);
					}
					walk.script_strings(maps[i].keys, maps[i].numEntries);
					walk.script_strings(maps[i].values, maps[i].numEntries);
				}
			}
		}

		template <typename Walk>
		void walk_rumble_entry(Walk& walk, WeaponDefRumbleEntry& entry)
		{
			walk.script_string(entry.unknown0);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, entry.unknown88);
			walk.asset(ASSET_TYPE_CURVE, entry.unknown90);
		}

		template <typename Walk>
		void walk_counted_arrays(Walk& walk, WeaponDefCountedArrays& arrays)
		{
			walk.array(arrays.unknown18, arrays.numUnknown18, 3);
			walk.array(arrays.unknown28, arrays.numUnknown28, 3);
		}

		template <typename Walk>
		void walk_anim_data_lists(Walk& walk, WeaponDefAnimDataList*& field, const unsigned int count)
		{
			if (const auto lists = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.array(lists[i].data, lists[i].numData, 3);
				}
			}
		}

		template <typename Walk>
		void walk_script_string_entries(Walk& walk, WeaponDefScriptStringEntry* entries)
		{
			for (auto i = 0; i < 19; i++)
			{
				walk.script_string(entries[i].name);
			}
		}

		template <typename Walk>
		void walk_int_array_block(Walk& walk, WeaponDefIntArrayBlock& block)
		{
			if (const auto arrays = walk.array(block.unknown20, 1, 7))
			{
				walk.array(arrays->unknown8, arrays->numUnknown8, 3);
				walk.array(arrays->unknown10, arrays->numUnknown8, 3);
			}
		}

		template <typename Walk>
		void walk_weapon_def(Walk& walk, WeaponDef* def)
		{
			walk.string(def->szInternalName);
			for (auto& model : def->models)
			{
				walk.asset(ASSET_TYPE_XMODEL, model);
			}
			walk.asset(ASSET_TYPE_XMODEL, def->unknown98);
			walk.asset(ASSET_TYPE_XMODEL, def->unknownA0);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->szXAnims);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->unknownB8);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->unknownC0);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->unknownC8);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->unknownD0);
			walk.asset(ASSET_TYPE_ANIM_PACKAGE, def->unknownD8);
			walk.asset(ASSET_TYPE_XANIMPARTS, def->unknownE0);
			walk.asset(ASSET_TYPE_XANIMPARTS, def->unknownE8);
			walk.asset(ASSET_TYPE_XANIMPARTS, def->unknownF0);
			walk.asset(ASSET_TYPE_XANIMPARTS, def->unknownF8);
			walk.string(def->szModeName);
			walk.string(def->unknown2A8);
			walk.script_strings(def->notetrackRumbleMapKeys, 16);
			walk.script_strings(def->notetrackRumbleMapValues, 16);
			walk.array(def->notetrackFXMapKeys, 16, 3);
			walk_asset_array(walk, ASSET_TYPE_VFX, def->notetrackFXMapValues, 16);
			walk.array(def->notetrackFXMapTagValues, 16, 3);
			walk.asset(ASSET_TYPE_IMAGE, def->unknown308);
			walk.asset(ASSET_TYPE_VFX_PACKAGE, def->vfxPackage);
			walk.asset(ASSET_TYPE_SFX_PACKAGE, def->sfxPackage);
			walk.asset(ASSET_TYPE_SCRIPTABLEVARIANT, def->unknown398);
			walk.asset(ASSET_TYPE_MATERIAL, def->unknown3A8);
			walk.asset(ASSET_TYPE_MATERIAL, def->unknown3B0);
			walk.asset(ASSET_TYPE_MATERIAL, def->unknown3B8);
			walk.asset(ASSET_TYPE_XMODEL, def->unknown4E0);
			walk.asset(ASSET_TYPE_XMODEL, def->unknown4E8);
			walk.asset(ASSET_TYPE_IMAGE, def->unknown4F0);
			walk.asset(ASSET_TYPE_IMAGE, def->unknown4F8);
			walk.asset(ASSET_TYPE_IMAGE, def->unknown500);
			walk.asset(ASSET_TYPE_IMAGE, def->unknown508);
			walk.asset(ASSET_TYPE_MATERIAL, def->unknown510);
			walk.asset(ASSET_TYPE_MATERIAL, def->unknown518);
			walk.string(def->szSharedAmmoCapName);

			walk_overlay(walk, def->overlay);

			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, def->swaySettings.adv.torsoGoalViewSpeedToMaxDeadzone_graph);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, def->swaySettings.adv.gunGoalViewSpeedToOffset_graph);
			walk.asset(ASSET_TYPE_XANIMPARTS, def->unknownAA0.anim);
			for (auto& pair : def->unknownAC8)
			{
				walk.asset(ASSET_TYPE_RUMBLE_GRAPH, pair.unknown70);
				walk.asset(ASSET_TYPE_RUMBLE_GRAPH, pair.unknown78);
			}

			walk.asset(ASSET_TYPE_XMODEL, def->unknown1828);
			walk.asset(ASSET_TYPE_VFX, def->unknown1838);
			walk.asset(ASSET_TYPE_VFX, def->unknown1840);
			walk.asset(ASSET_TYPE_VFX, def->unknown1848);
			walk.asset(ASSET_TYPE_VFX, def->unknown1850);
			walk.asset(ASSET_TYPE_VFX, def->unknown1858);
			walk.array(def->parallelBounce, 0x40, 3);
			walk.array(def->perpendicularBounce, 0x40, 3);
			walk.asset(ASSET_TYPE_VFX, def->unknown18B8);
			walk.asset(ASSET_TYPE_VFX, def->unknown18C0);
			walk.asset(ASSET_TYPE_VFX, def->unknown18C8);
			walk.asset(ASSET_TYPE_VFX, def->unknown18D0);
			walk.asset(ASSET_TYPE_VFX, def->unknown18D8);
			walk.asset(ASSET_TYPE_VFX, def->unknown18F8);

			for (auto& pair : def->unknown1E80)
			{
				walk.asset(ASSET_TYPE_CURVE, pair.unknown0);
				walk.asset(ASSET_TYPE_CURVE, pair.unknown8);
			}
			for (auto& block : def->unknown2100)
			{
				walk_counted_arrays(walk, block.unknown8);
				walk_counted_arrays(walk, block.unknown38);
			}

			if (const auto entries = walk.array(def->unknown22A0, 0x13, 7))
			{
				for (auto i = 0; i < 0x13; i++)
				{
					walk_rumble_entry(walk, entries[i]);
				}
			}
			if (const auto entries = walk.array(def->unknown22B0, def->numUnknown22B0, 7))
			{
				for (auto i = 0; i < def->numUnknown22B0; i++)
				{
					if (const auto entry = walk.array(entries[i], 1, 7))
					{
						walk_rumble_entry(walk, *entry);
					}
				}
			}

			for (auto& graph : def->accuracyGraphs)
			{
				walk.asset(ASSET_TYPE_WEAPONACCURACY, graph);
			}
			walk.string(def->szUseHintString);
			walk.string(def->dropHintString);
			walk.string(def->szScript);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown24A0);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown24A8);
			walk.asset(ASSET_TYPE_TRIGGEREFFECT, def->unknown24B0);
			walk.asset(ASSET_TYPE_TRIGGEREFFECT, def->unknown24B8);
			walk.asset(ASSET_TYPE_TRACER, def->unknown24D8);
			walk.asset(ASSET_TYPE_TRACER, def->unknown24E0);
			walk.asset(ASSET_TYPE_LASER, def->unknown24E8);
			walk.asset(ASSET_TYPE_LASER, def->unknown24F0);
			walk.asset(ASSET_TYPE_LASER, def->unknown24F8);
			walk.asset(ASSET_TYPE_LASER, def->unknown2500);
			walk.asset(ASSET_TYPE_VFX, def->unknown2530);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2538);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2620);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2628);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2630);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2638);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2640);
			walk.asset(ASSET_TYPE_VFX, def->unknown2648);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2660);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2678);
			walk.asset(ASSET_TYPE_XMODEL, def->unknown2740);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2828);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2830);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2840);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2848);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2860);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2868);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2878);
			walk.asset(ASSET_TYPE_GESTURE, def->unknown2880);
			walk.asset(ASSET_TYPE_VFX, def->unknown2890);
			walk.asset(ASSET_TYPE_VFX, def->unknown28C8);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2928);
			walk.asset(ASSET_TYPE_XMODEL, def->unknown2938);
			walk.asset(ASSET_TYPE_VFX, def->unknown29C0);

			if (const auto overrides = walk.array(def->animOverrides, def->numAnimOverrides, 7))
			{
				for (auto i = 0u; i < def->numAnimOverrides; i++)
				{
					walk_anim_data_lists(walk, overrides[i].lists, overrides[i].numLists);
					for (auto& package : overrides[i].packages)
					{
						walk.asset(ASSET_TYPE_ANIM_PACKAGE, package);
					}
				}
			}
			for (auto& pair : def->unknown29E8)
			{
				walk.asset(ASSET_TYPE_ANIM_PACKAGE, pair.unknown8);
				walk.asset(ASSET_TYPE_ANIM_PACKAGE, pair.unknown10);
			}
			if (const auto overrides = walk.array(def->sfxOverrides, def->numSfxOverrides, 7))
			{
				for (auto i = 0u; i < def->numSfxOverrides; i++)
				{
					walk_anim_data_lists(walk, overrides[i].lists, overrides[i].numLists);
					walk.asset(ASSET_TYPE_SFX_PACKAGE, overrides[i].unknown10);
					walk.asset(ASSET_TYPE_SFX_PACKAGE, overrides[i].unknown18);
				}
			}
			if (const auto overrides = walk.array(def->vfxOverrides, def->numVfxOverrides, 7))
			{
				for (auto i = 0u; i < def->numVfxOverrides; i++)
				{
					walk_anim_data_lists(walk, overrides[i].lists, overrides[i].numLists);
					walk.asset(ASSET_TYPE_VFX_PACKAGE, overrides[i].unknown10);
					walk.asset(ASSET_TYPE_VFX_PACKAGE, overrides[i].unknown18);
				}
			}

			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2B40.rumble);
			walk_script_string_entries(walk, def->unknown2B40.entries);
			walk.asset(ASSET_TYPE_RUMBLE, def->unknown2DC0.rumble);
			walk_script_string_entries(walk, def->unknown2DC0.entries);
			walk_script_string_entries(walk, def->unknown30C4);
			walk_script_string_entries(walk, def->unknown32D8);
			walk_int_array_block(walk, def->unknown34F0);
			walk_int_array_block(walk, def->unknown3520);
			for (auto& data : def->unknown3560)
			{
				walk.array(data, 1, 3);
			}
		}

		template <typename Walk>
		void walk_weapon(Walk walk, WeaponCompleteDef& asset)
		{
			walk.string(asset.szInternalName);
			if (const auto def = walk.array(asset.weapDef, 1, 7))
			{
				walk_weapon_def(walk, def);
			}
			walk.asset(ASSET_TYPE_WEAPON, asset.unknown28);
			walk.string(asset.szDisplayName);
			walk.string(asset.unknown48);
			walk.array(asset.hideTags, 0x20, 3);
			walk_attachment_slots(walk, asset.attachments);
			for (auto& list : asset.curveSets)
			{
				if (const auto sets = walk.array(list.sets, list.numSets, 7))
				{
					for (auto i = 0u; i < list.numSets; i++)
					{
						for (auto& curve : sets[i].curves)
						{
							walk.asset(ASSET_TYPE_CURVE, curve);
						}
					}
				}
			}
			walk_attachment_slots(walk, asset.unknown240);
			walk_asset_array(walk, ASSET_TYPE_WEAPONBLUEPRINT, asset.blueprints.blueprints, asset.blueprints.numBlueprints);
			if (const auto data = walk.array(asset.blueprints.data, asset.blueprints.numBlueprints, 7))
			{
				for (auto i = 0u; i < asset.blueprints.numBlueprints; i++)
				{
					walk.array(data[i], 1, 3);
				}
			}
			walk.script_strings(asset.notetrackSoundMapKeys, asset.numNotetrackSoundMappings);
			walk.script_strings(asset.notetrackSoundMapValues, asset.numNotetrackSoundMappings);
			walk_script_string_maps(walk, asset.notetrackOverrides, asset.numNotetrackOverrides, true);
			walk_script_string_maps(walk, asset.unknown378, asset.numUnknown378, false);
			walk.array(asset.unknown388, asset.numUnknown388, 7);
			walk.asset(ASSET_TYPE_MATERIAL, asset.killIconMat);
			walk.asset(ASSET_TYPE_MATERIAL, asset.dpadIconMat);
			walk.asset(ASSET_TYPE_MATERIAL, asset.dpadIconInactiveMat);
			walk.asset(ASSET_TYPE_IMAGE, asset.killIconImg);
			walk.asset(ASSET_TYPE_IMAGE, asset.dpadIconImg);
			walk.asset(ASSET_TYPE_IMAGE, asset.dpadIconInactiveImg);
			walk.string(asset.szAltModeInactiveName);
			walk.string(asset.dynamicIconAnimationName);
			walk.string(asset.szLUIWeaponInfoWidgetName);
			walk.string(asset.szLUIWeaponInfoWidgetTag);
			walk.string(asset.szLUICrosshairWidget);
			if (const auto list = walk.array(asset.unknown4B8, 1, 7))
			{
				walk_asset_array(walk, ASSET_TYPE_IMAGE, list->images, list->numImages);
			}
		}
	}

	template <typename Walk>
	void weapon_attachment::walk(Walk walk, WeaponAttachment& asset)
	{
		walk.string(asset.szInternalName);
		walk.string(asset.szDisplayName);
		walk.script_string(asset.internalName);
		walk.script_string(asset.overrideCategoryName);
		if (const auto tunables = walk.array(asset.tunables, 1, 7))
		{
			walk_tunables(walk, *tunables);
		}
		walk_asset_array(walk, ASSET_TYPE_ATTACHMENTBLUEPRINT, asset.blueprints.blueprints, asset.blueprints.numBlueprints);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownD8);
		walk.script_string(asset.attachPoint);
		walk.script_string(asset.unknown134);
		walk.script_strings(asset.hideTags, asset.numHideTags);
		walk.script_strings(asset.hideTagsNonViewModel, asset.numHideTagsNonViewModel);
		walk.script_strings(asset.showTags, asset.numShowTags);
		for (auto& attachment : asset.unknown170)
		{
			walk.asset(ASSET_TYPE_ATTACHMENT, attachment);
		}
		walk.asset(ASSET_TYPE_XMODEL, asset.fallbackWorldModel);
		walk.asset(ASSET_TYPE_XMODEL, asset.fallbackViewModel);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown110);
		walk_asset_array(walk, ASSET_TYPE_XMODEL, asset.worldModelVariations, asset.numModelVariations);
		walk_asset_array(walk, ASSET_TYPE_XMODEL, asset.viewModelVariations, asset.numModelVariations);
		walk.array(asset.unknown220, asset.numUnknown220, 3);
		walk.array(asset.unknown230, asset.numUnknown230, 3);
		walk.array(asset.unknown240, asset.numUnknown240, 3);
		walk_asset_array(walk, ASSET_TYPE_RETICLE, asset.reticles, asset.numReticles);
		walk_asset_array(walk, ASSET_TYPE_RETICLE, asset.altReticles, asset.numAltReticles);
		walk.array(asset.ammogeneral, 1, 3);
		walk.array(asset.unknown260, 1, 7);
		if (const auto impact_fx = walk.array(asset.unknown268, 1, 7))
		{
			walk.asset(ASSET_TYPE_IMPACTFXTABLE, impact_fx->impactFxTable);
		}
		walk.array(asset.impact, 1, 3);
		walk.array(asset.unknown278, 1, 0);
		walk.array(asset.unknown280, 1, 3);
		walk.string(asset.dynamicAttachmentAnimateSeq);
		walk.asset(ASSET_TYPE_IMAGE, asset.dynamicAttachmentIcon);
		walk.asset(ASSET_TYPE_ATTACHMENT, asset.unknown2A8);
		walk.asset(ASSET_TYPE_ATTACHMENT, asset.unknown2B0);
		if (const auto tracer = walk.array(asset.tracer, 1, 7))
		{
			walk.asset(ASSET_TYPE_TRACER, tracer->tracerType);
		}
		walk.array(asset.penetration, 1, 3);
		walk.array(asset.sight, 1, 3);
		walk.array(asset.holdBreath, 1, 0);
		walk.array(asset.unknown2D8, 1, 0);
		walk.array(asset.unknown2E0, 1, 7);
		walk.array(asset.unknown2E8, 1, 0);
		if (const auto general = walk.array(asset.general, 1, 7))
		{
			walk.asset(ASSET_TYPE_MATERIAL, general->reticleCenter);
			walk.asset(ASSET_TYPE_MATERIAL, general->reticleSide);
			walk.asset(ASSET_TYPE_MATERIAL, general->reticleOnePiece);
			walk.string(general->szLUICrosshairWidget);
			if (const auto list = walk.array(general->unknown38, 1, 7))
			{
				walk_asset_array(walk, ASSET_TYPE_IMAGE, list->images, list->numImages);
			}
		}
		if (const auto laser = walk.array(asset.laser, 1, 7))
		{
			walk.asset(ASSET_TYPE_LASER, laser->laserTypeViewModel);
			walk.asset(ASSET_TYPE_LASER, laser->laserTypeViewModelAlt);
			walk.asset(ASSET_TYPE_LASER, laser->laserTypeFriendly);
			walk.asset(ASSET_TYPE_LASER, laser->laserTypeEnemy);
		}
		walk.array(asset.post, 1, 3);
		walk.array(asset.unknown300, 1, 0);
		walk.array(asset.aimAssist, 1, 3);
		walk.array(asset.targetAssist, 1, 3);
		walk.array(asset.unknown320, 1, 3);
		walk.array(asset.unknown328, 1, 3);
		walk.array(asset.unknown330, 1, 3);
		walk.array(asset.melee, 1, 3);
		walk.array(asset.unknown340, 1, 3);
		walk.array(asset.adsSettings, 1, 3);
		walk.array(asset.adsSettingsMain, 1, 3);
		walk.array(asset.unknown358, 1, 3);
		walk.array(asset.unknown360, 1, 3);
		walk.array(asset.unknown368, 1, 3);
		walk.array(asset.unknown370, 1, 3);
		walk.array(asset.adsReloadSettings, 1, 0);
		walk.array(asset.scopeDriftSettings, 1, 3);
		walk.array(asset.scopeDriftSettingsMain, 1, 3);
		if (const auto table = walk.array(asset.unknown390, 1, 3))
		{
			for (auto& entries : table->entries)
			{
				for (auto& entry : entries)
				{
					walk.script_string(entry.key);
				}
			}
		}
		walk.array(asset.hipSpread, 1, 3);
		walk.array(asset.unknown3A0, 1, 3);
		walk.array(asset.unknown3A8, 1, 3);
		walk.array(asset.slideSpread, 1, 3);
		walk.array(asset.unknown3B8, 1, 3);
		walk.array(asset.gunTilt, 1, 3);
		walk.array(asset.kickScaling, 1, 3);
		walk.array(asset.unknown3D0, 1, 3);
		if (const auto overlay = walk.array(asset.adsOverlay, 1, 7))
		{
			walk_overlay(walk, overlay->overlay);
			walk.asset(ASSET_TYPE_ATTACHMENT, overlay->hybridScopeAttachment);
		}
		walk.array(asset.outline, 1, 3);
		if (const auto ui = walk.array(asset.ui, 1, 7))
		{
			walk.asset(ASSET_TYPE_IMAGE, ui->hudIcon);
			walk.asset(ASSET_TYPE_IMAGE, ui->pickupIcon);
			walk.asset(ASSET_TYPE_IMAGE, ui->dangerIconImg);
			walk.asset(ASSET_TYPE_IMAGE, ui->throwBackIconImg);
			walk.asset(ASSET_TYPE_MATERIAL, ui->dangerIconMat);
			walk.asset(ASSET_TYPE_MATERIAL, ui->throwBackIconMat);
			walk.asset(ASSET_TYPE_IMAGE, ui->dpadIconImg);
			walk.asset(ASSET_TYPE_IMAGE, ui->dpadIconInactiveImg);
			walk.asset(ASSET_TYPE_MATERIAL, ui->dpadIconMat);
			walk.asset(ASSET_TYPE_MATERIAL, ui->dpadIconInactiveMat);
		}
		if (const auto rumbles = walk.array(asset.rumbles, 1, 7))
		{
			walk.asset(ASSET_TYPE_RUMBLE, rumbles->fireRumble);
			walk.asset(ASSET_TYPE_RUMBLE, rumbles->meleeImpactRumble);
			walk.asset(ASSET_TYPE_TRIGGEREFFECT, rumbles->unknown10);
			walk.asset(ASSET_TYPE_TRIGGEREFFECT, rumbles->unknown18);
		}
		walk.array(asset.unknown3F8, 1, 3);
		if (const auto projectile = walk.array(asset.projectile, 1, 7))
		{
			walk.asset(ASSET_TYPE_XMODEL, projectile->unknown10);
			walk.asset(ASSET_TYPE_ATTACHMENT, projectile->unknown20);
			walk_vfx(walk, projectile->unknown30);
			walk_vfx(walk, projectile->unknown50);
			walk_vfx(walk, projectile->unknown58);
			walk_vfx(walk, projectile->unknown60);
			walk_vfx(walk, projectile->unknown68);
			walk_vfx(walk, projectile->unknown90);
			walk_vfx(walk, projectile->unknown98);
			walk_vfx(walk, projectile->unknownA0);
			walk_vfx(walk, projectile->unknownA8);
			walk_vfx(walk, projectile->unknownB8);
		}
		if (const auto charged = walk.array(asset.charged, 1, 7))
		{
			walk_vfx(walk, charged->chargeMeterEffect);
			walk.asset(ASSET_TYPE_RUMBLE, charged->chargeRumble);
		}
		walk.array(asset.adsAltSwitch, 1, 3);
		walk.array(asset.regeneration, 1, 3);
		walk.array(asset.heat, 1, 3);
		walk.array(asset.unknown428, 1, 3);
		walk.array(asset.unknown430, 1, 3);
		walk.array(asset.unknown438, 1, 3);
		walk.array(asset.unknown440, 1, 3);
		walk.array(asset.burst, 1, 3);
		walk.array(asset.hitmarker, 1, 3);
		walk.array(asset.adsMovement, 1, 3);
		if (const auto info = walk.array(asset.unknown460, 1, 7))
		{
			if (const auto calculated = walk.array(info->calculated, 1, 7))
			{
				walk.array(calculated->unknown8, calculated->numEntries, 3);
				walk.array(calculated->unknown10, calculated->numEntries, 3);
			}
		}
		walk.array(asset.unknown468, 1, 3);
		walk.array(asset.unknown470, 1, 3);
		walk.array(asset.unknown478, 1, 3);
		walk.array(asset.unknown480, 1, 3);
		walk.array(asset.unknown488, 1, 3);
		if (const auto graphs = walk.array(asset.unknown490, 1, 7))
		{
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, graphs->unknown68);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, graphs->unknownA0);
		}
		if (const auto graphs = walk.array(asset.unknown498, 1, 7))
		{
			for (auto& pair : graphs->pairs)
			{
				walk.asset(ASSET_TYPE_RUMBLE_GRAPH, pair.unknown70);
				walk.asset(ASSET_TYPE_RUMBLE_GRAPH, pair.unknown78);
			}
		}
		walk.array(asset.unknown4A0, 1, 3);
		walk.array(asset.unknown4A8, 1, 3);
		walk.array(asset.unknown4B0, 1, 3);
		walk.array(asset.unknown4B8, 1, 3);
		walk.array(asset.unknown4C0, 1, 3);
		if (const auto entries = walk.array(asset.unknown4C8, 19, 3))
		{
			for (auto i = 0; i < 19; i++)
			{
				walk.script_string(entries[i].key);
			}
		}
		walk.array(asset.unknown4D0, 1, 3);
		walk.array(asset.unknown4E0, 1, 3);
		walk.array(asset.unknown4E8, 1, 0);
		walk.string(asset.szAltModeName);
		walk.string(asset.szAltModeInactiveName);
		walk.string(asset.szLUIWeaponInfoWidgetName);
		walk.string(asset.szLUIWeaponInfoWidgetTag);
		walk.asset(ASSET_TYPE_IMAGE, asset.altModeIcon);
		walk.array(asset.unknown648, 1, 3);
		walk.array(asset.unknown650, 1, 3);
		walk.array(asset.unknown660, asset.numUnknown660, 3);
	}

	template class walked_asset<weapon_attachment, WeaponAttachment, ASSET_TYPE_ATTACHMENT>;

	template <typename Walk>
	void vfx_package::walk(Walk walk, WeaponVFXPackage& asset)
	{
		if (const auto defs = walk.array(asset.vfx, 1, 7))
		{
			for (auto& effect : defs->unknown0)
			{
				walk_vfx(walk, effect);
			}
			if (const auto reactive = walk.array(defs->reactivePackages, 1, 7))
			{
				for (auto& package : reactive->unknown0)
				{
					walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, package);
				}
				for (auto& package : reactive->unknown70)
				{
					walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, package);
				}
			}
			for (auto& effect : defs->unknownA8)
			{
				walk_vfx(walk, effect);
			}
			walk.asset(ASSET_TYPE_VFX_PACKAGE, defs->unknown168);
		}
	}

	template class walked_asset<vfx_package, WeaponVFXPackage, ASSET_TYPE_VFX_PACKAGE>;

	template <typename Walk>
	void weapon_accuracy::walk(Walk walk, WeaponAccuracyDef& asset)
	{
		walk.array(asset.knots, asset.knotCount, 3);
	}

	template class walked_asset<weapon_accuracy, WeaponAccuracyDef, ASSET_TYPE_WEAPONACCURACY>;

	template <typename Walk>
	void trigger_effect::walk(Walk, TriggerEffect&)
	{
	}

	template class walked_asset<trigger_effect, TriggerEffect, ASSET_TYPE_TRIGGEREFFECT>;

	template <typename Walk>
	void attachment_blueprint::walk(Walk walk, AttachmentBlueprint& asset)
	{
		walk.string(asset.unknown8);
		for (auto& model : asset.unknown10)
		{
			walk.asset(ASSET_TYPE_XMODEL, model);
		}
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
		walk.asset(ASSET_TYPE_IMAGE, asset.tracerIcon);
		walk.asset(ASSET_TYPE_IMAGE, asset.tracerAnimation);
		walk.asset(ASSET_TYPE_IMAGE, asset.dismembermentIcon);
		walk.asset(ASSET_TYPE_IMAGE, asset.deathFXImage);
		walk.string(asset.unknown60);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown68);
		walk.asset(ASSET_TYPE_TRACER, asset.tracer);
		walk.asset(ASSET_TYPE_IMPACTFXTABLE, asset.impactFxTable);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown98);
		walk.asset(ASSET_TYPE_RETICLE, asset.unknownA8);
		walk.asset(ASSET_TYPE_RETICLE, asset.unknownB0);
		for (auto& laser : asset.unknownC0)
		{
			walk.asset(ASSET_TYPE_LASER, laser);
		}
		walk.string(asset.unknownE8);
		walk.string(asset.unknown100);
		walk.string(asset.unknown110);
		walk.string(asset.unknown118);
		walk_script_bundle_data(walk, asset.bundle);
	}

	template class walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>;

	template <typename Walk>
	void weapon_blueprint::walk(Walk walk, WeaponBlueprint& asset)
	{
		walk.string(asset.unknown10);
		for (auto& attachment : asset.attachments)
		{
			walk.asset(ASSET_TYPE_ATTACHMENT, attachment);
		}
		for (auto& blueprint : asset.attachmentBlueprints)
		{
			walk.asset(ASSET_TYPE_ATTACHMENTBLUEPRINT, blueprint);
		}
		for (auto& image : asset.unknown108)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}
		walk.string(asset.unknown160);
		walk.string(asset.unknown170);
		walk.asset(ASSET_TYPE_CAMO, asset.camo);
		walk_script_bundle_data(walk, asset.bundle);
	}

	template class walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>;

	void weapon::read(zone_reader& reader, WeaponCompleteDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		walk_weapon(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void weapon::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		walk_weapon(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void weapon::dump(WeaponCompleteDef* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("weapon\\"s + asset_file_name(xhash_name(asset->name)) + ".weaponb"))
		{
			return;
		}

		dump.dump_single(asset);
		walk_weapon(dump_walk{dump}, *asset);
		dump.close();
	}

	WeaponCompleteDef* weapon::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("weapon\\"s + asset_file_name(name) + ".weaponb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing weapon \"%s\"...", name.data());

		auto* asset = read.read_single<WeaponCompleteDef>();
		asset->name = parsed_asset_hash(asset->name, name);
		walk_weapon(parse_script_walk{{read, mem}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void weapon::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<WeaponCompleteDef>();
			this->asset_->name = xhash_reference(name.substr(1));
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void weapon::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			walk_weapon(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	void weapon::load_depending(zone_base* zone)
	{
		if (!this->referenced())
		{
			walk_weapon(depend_walk{zone}, *this->asset_);
		}
	}

	std::string weapon::name()
	{
		return this->name_;
	}

	std::int32_t weapon::type()
	{
		return ASSET_TYPE_WEAPON;
	}
}
