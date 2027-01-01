#include <std_include.hpp>

#include "../include.hpp"
#include "animpackage.hpp"
#include "material.hpp"
#include "rumble.hpp"
#include "sound.hpp"
#include "vfx.hpp"
#include "weapon.hpp"
#include "xmodel.hpp"

#include <iw9/assets/reticle.hpp>
#include <iw9/assets/sound.hpp>
#include <iw9/assets/weapon.hpp>

namespace zonetool::iw8::converter::iw9::weapon
{
	namespace target = zonetool::iw9;

	namespace
	{
		const char* non_null_string(const char* value)
		{
			return value ? value : "";
		}

		target::XHash image_name(const char* name)
		{
			return std::string_view(name).find('*') != std::string_view::npos ? target::xhash(name) : target::xhash_named(name);
		}

		template <typename T>
		T* named_reference(const char* name, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<T>();
			result->name = target::xhash_named(name);
			return result;
		}

		template <typename T>
		T* copy_fixed_array(const T* values, const unsigned int count, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate_array<T>(count);
			if (values)
			{
				std::copy_n(values, count, result);
			}

			return result;
		}

		void convert_notetrack_maps(const WeaponCompleteDef* complete, const WeaponDef* asset, target::WeaponDef* result, utils::memory::allocator& allocator)
		{
			result->notetrackRumbleMapKeys = copy_fixed_array(asset->notetrackRumbleMapKeys, 16, allocator);
			result->notetrackRumbleMapValues = copy_fixed_array(asset->notetrackRumbleMapValues, 16, allocator);
			result->notetrackFXMapKeys = allocator.allocate_array<unsigned int>(16);
			result->notetrackFXMapValues = allocator.allocate_array<target::ParticleSystemDef*>(16);
			result->notetrackFXMapTagValues = allocator.allocate_array<unsigned int>(16);

			if (asset->notetrackFXMapKeys && std::any_of(asset->notetrackFXMapKeys, asset->notetrackFXMapKeys + 16, [](const scr_string_t key) { return key != 0; }))
			{
				ZONETOOL_WARNING("weapon \"%s\": notetrack fx map is not converted", complete->szInternalName);
			}
		}

		template <typename T>
		T* copy_array(const T* values, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!values || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<T>(count);
			std::copy_n(values, count, result);
			return result;
		}

		target::GfxImage* image_reference(const GfxImage* image, utils::memory::allocator& allocator)
		{
			if (!image)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxImage>();
			result->name = image_name(image->name);
			return result;
		}

		target::WeaponSFXPackage* sfx_package_reference(const WeaponSFXPackage* package, utils::memory::allocator& allocator)
		{
			return package ? named_reference<target::WeaponSFXPackage>(package->name, allocator) : nullptr;
		}

		target::WeaponVFXPackage* vfx_package_reference(const WeaponVFXPackage* package, utils::memory::allocator& allocator)
		{
			return package ? named_reference<target::WeaponVFXPackage>(package->name, allocator) : nullptr;
		}

		target::RumbleGraph* rumble_graph_reference(const RumbleGraph* graph, utils::memory::allocator& allocator)
		{
			if (!graph || !graph->name)
			{
				return nullptr;
			}

			static std::unordered_set<std::string> dumped;
			if (dumped.emplace(graph->name).second)
			{
				if (const auto loaded = static_cast<RumbleGraph*>(db_find_asset(ASSET_TYPE_RUMBLE_GRAPH, graph->name)))
				{
					rumble::dump(loaded);
				}
			}

			return named_reference<target::RumbleGraph>(graph->name, allocator);
		}

		target::SceneZoomSettings convert_scene_zoom(const SceneZoomSettings& asset)
		{
			target::SceneZoomSettings result{};
			result.adsZoomCount = asset.adsZoomCount;
			std::ranges::copy(asset.adsZoomFov, result.adsZoomFov);
			std::ranges::copy(asset.adsReloadFov, result.adsReloadFov);
			std::ranges::copy(asset.adsZoomFovTransitionTime, result.adsZoomFovTransitionTime);
			result.adsZoomFovLerpType = static_cast<target::AdsOffsetInterpolationType>(asset.adsZoomFovLerpType);
			result.adsZoomInFrac = asset.adsZoomInFrac;
			result.adsZoomOutFrac = asset.adsZoomOutFrac;
			result.adsFOVNVG = asset.adsFOVNVG;
			result.adsReloadFovNVG = asset.adsReloadFovNVG;
			result.adsZoomLevelIndexResetOnToggle = asset.adsZoomLevelIndexResetOnToggle;
			return result;
		}

		target::WeaponZoomSettings convert_weapon_zoom(const WeaponZoomSettings& asset)
		{
			target::WeaponZoomSettings result{};
			result.adsZoomFov = asset.adsZoomFov;
			result.adsZoomFovLerpType = static_cast<target::AdsOffsetInterpolationType>(asset.adsZoomFovLerpType);
			result.adsZoomFovXOffset = asset.adsZoomFovXOffset;
			result.adsReloadZoomFov = asset.adsReloadZoomFov;
			result.adsReloadZoomFovXOffset = asset.adsReloadZoomFovXOffset;
			result.adsNVGZoomFov = asset.adsNVGZoomFov;
			result.adsNVGZoomFovXOffset = asset.adsNVGZoomFovXOffset;
			result.adsNVGReloadZoomFov = asset.adsNVGReloadZoomFov;
			result.adsNVGReloadZoomFovXOffset = asset.adsNVGReloadZoomFovXOffset;
			result.adsZoomInFrac = asset.adsZoomInFrac;
			result.adsZoomOutFrac = asset.adsZoomOutFrac;
			result.adsZoomFovXOffsetOverride = asset.adsZoomFovXOffsetOverride;
			result.adsReloadFovXOffsetOverride = asset.adsReloadFovXOffsetOverride;
			return result;
		}

		target::ZoomSettings convert_zoom_settings(const ZoomSettings& asset)
		{
			return {convert_scene_zoom(asset.scene), convert_weapon_zoom(asset.weapon)};
		}

		void convert_damage_data(const WeaponDamageInfo& asset, target::WeaponDef* result)
		{
			for (auto i = 0; i < 3; i++)
			{
				const auto& source = asset.damageData[i];
				auto& data = result->damageData[i];
				data.minDamage = source.minDamage;
				data.mid1Damage = source.mid1Damage;
				data.mid2Damage = source.mid2Damage;
				data.mid3Damage = source.mid3Damage;
				data.damage = source.damage;
				data.maxDamageRange = source.maxDamageRange;
				data.mid1DamageRange = source.mid1DamageRange;
				data.mid2DamageRange = source.mid2DamageRange;
				data.mid3DamageRange = source.mid3DamageRange;
				data.minDamageRange = source.minDamageRange;
			}

			result->deathAnimDamageType = static_cast<target::AnimDamageType>(asset.deathAnimDamageType);
			result->terminateAtRange = asset.terminateAtRange;
		}

		void convert_overlay(const ADSOverlay& asset, target::ADSOverlay& result, utils::memory::allocator& allocator)
		{
			result.shaderMat = material::reference(asset.shaderMat, allocator);
			result.shaderLowResMat = material::reference(asset.shaderLowResMat, allocator);
			result.shaderEMPMat = material::reference(asset.shaderEMPMat, allocator);
			result.shaderEMPLowResMat = material::reference(asset.shaderEMPLowResMat, allocator);
			result.shaderImg = image_reference(asset.shaderImg, allocator);
			result.shaderLowResImg = image_reference(asset.shaderLowResImg, allocator);
			result.shaderEMPImg = image_reference(asset.shaderEMPImg, allocator);
			result.shaderEMPLowResImg = image_reference(asset.shaderEMPLowResImg, allocator);
			result.applyVisionSet = asset.applyVisionSet;
			result.reticle = static_cast<target::weapOverlayReticle_t>(asset.reticle);
			result.width = asset.width;
			result.height = asset.height;
			result.widthSplitscreen = asset.widthSplitscreen;
			result.heightSplitscreen = asset.heightSplitscreen;
			result.visionSetName = asset.visionSetName;
			result.visionSetADSFraction = asset.visionSetADSFraction;
			result.visionSetBlendInTimeMs = asset.visionSetBlendInTimeMs;
			result.visionSetBlendOutTimeMs = asset.visionSetBlendOutTimeMs;
		}

		target::WeaponAccuracyDef* convert_accuracy(const char* name, const unsigned short knot_count, const vec2_t* knots,
			utils::memory::allocator& allocator)
		{
			if (!name || !*name)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::WeaponAccuracyDef>();
			result->name = target::xhash_named(name);
			result->knotCount = knot_count;
			result->knots = allocator.allocate_array<target::vec2_t>(knot_count);
			for (auto i = 0u; i < knot_count; i++)
			{
				result->knots[i][0] = knots[i][0];
				result->knots[i][1] = knots[i][1];
			}
			return result;
		}

		void convert_models(const WeaponDef* asset, target::WeaponDef* result, utils::memory::allocator& allocator)
		{
			const XModel* models[]
			{
				asset->gunXModel,
				asset->gunXModelLeftHand,
				asset->gunXModelRightHand,
				asset->defaultViewModel,
				asset->defaultWorldModelLeftHand,
				asset->defaultWorldModelRightHand,
				asset->worldModel,
				asset->worldXModelLeftHand,
				asset->worldXModelRightHand,
				asset->defaultWorldModel,
				asset->censorshipWorldModel,
				asset->censorshipWorldModelLeftHand,
				asset->censorshipWorldModelRightHand,
				asset->playerShadowModel,
				asset->playerShadowModelLeftHand,
				asset->playerShadowModelRightHand,
				asset->handXModel,
			};
			static_assert(std::size(models) == std::size(target::WeaponDef{}.models));

			for (auto i = 0u; i < std::size(models); i++)
			{
				result->models[i] = xmodel::reference(models[i], allocator);
			}
		}

		target::weapType_t convert_weapon_type(const WeaponDef* asset, const char* name)
		{
			switch (asset->weapType)
			{
			case WEAPTYPE_BULLET:
				return target::WEAPTYPE_BULLET;
			case WEAPTYPE_GRENADE:
				return target::WEAPTYPE_GRENADE;
			case WEAPTYPE_PROJECTILE:
				return target::WEAPTYPE_PROJECTILE;
			case WEAPTYPE_RIOTSHIELD:
				return target::WEAPTYPE_RIOTSHIELD;
			default:
				ZONETOOL_WARNING("weapon \"%s\": weapon type %d has no proven IW9 value", name, asset->weapType);
				return static_cast<target::weapType_t>(asset->weapType);
			}
		}

		target::weapClass_t convert_weapon_class(const WeaponDef* asset, const char* name)
		{
			switch (asset->weapClass)
			{
			case WEAPCLASS_RIFLE:
				return target::WEAPCLASS_RIFLE;
			case WEAPCLASS_SNIPER:
				return target::WEAPCLASS_SNIPER;
			case WEAPCLASS_MG:
				return target::WEAPCLASS_MG;
			case WEAPCLASS_SMG:
				return target::WEAPCLASS_SMG;
			case WEAPCLASS_SPREAD:
				return target::WEAPCLASS_SPREAD;
			case WEAPCLASS_PISTOL:
				return target::WEAPCLASS_PISTOL;
			case WEAPCLASS_GRENADE:
				return target::WEAPCLASS_GRENADE;
			case WEAPCLASS_ROCKETLAUNCHER:
				return target::WEAPCLASS_ROCKETLAUNCHER;
			case WEAPCLASS_ITEM:
				return target::WEAPCLASS_ITEM;
			case WEAPCLASS_NONE:
				return target::WEAPCLASS_NONE;
			default:
				ZONETOOL_WARNING("weapon \"%s\": weapon class %d has no proven IW9 value", name, asset->weapClass);
				return target::WEAPCLASS_NONE;
			}
		}

		int convert_player_anim_type(const WeaponDef* asset, const char* name)
		{
			if (asset->playerAnimType > 17)
			{
				return asset->playerAnimType - 1; // IW9 lacks one IW8 entry in 15..17
			}

			if (asset->playerAnimType > 14)
			{
				ZONETOOL_WARNING("weapon \"%s\": player anim type %d has no proven IW9 value", name, asset->playerAnimType);
			}

			return asset->playerAnimType;
		}

		void convert_move_scales(const WeaponDef* asset, target::WeaponDef* result)
		{
			result->unknown5B8 = asset->moveSpeedScale;
			result->unknown5C4 = asset->moveSpeedScale;
			result->unknown5CC = asset->moveSpeedScale;
			result->unknown5D0 = asset->moveSpeedScale;
			result->unknown5D4 = asset->moveSpeedScale;
			result->unknown5C0 = asset->adsMoveSpeedScale;
			result->unknown5C8 = asset->adsMoveSpeedScale;
			result->unknown5D8 = 1.0f;
			result->unknown5DC = 1.0f;
			result->unknown5E0 = 1.0f;
			result->unknown5EC = 1.0f;

			result->unknown5BC = 0.4f;
			switch (result->weapClass)
			{
			case target::WEAPCLASS_RIFLE:
				result->unknown5E4 = 0.8f;
				result->unknown5E8 = 0.8f;
				break;
			case target::WEAPCLASS_SNIPER:
				result->unknown5E4 = 0.78f;
				result->unknown5E8 = 0.5f;
				break;
			case target::WEAPCLASS_MG:
				result->unknown5E4 = 0.75f;
				result->unknown5E8 = 0.4f;
				break;
			case target::WEAPCLASS_SMG:
				result->unknown5E4 = 0.9f;
				result->unknown5E8 = 0.9f;
				break;
			case target::WEAPCLASS_SPREAD:
				result->unknown5E4 = 0.85f;
				result->unknown5E8 = 0.85f;
				break;
			case target::WEAPCLASS_GRENADE:
			case target::WEAPCLASS_ROCKETLAUNCHER:
				result->unknown5E4 = 0.75f;
				result->unknown5E8 = 0.3f;
				break;
			case target::WEAPCLASS_PISTOL:
				result->unknown5E4 = 1.0f;
				result->unknown5E8 = 1.0f;
				break;
			default:
				result->unknown5BC = 1.0f;
				result->unknown5E4 = 1.0f;
				result->unknown5E8 = 1.0f;
				break;
			}
		}

		void convert_scalars(const WeaponDef* asset, target::WeaponDef* result)
		{
			result->iFireTime = asset->iFireTime;
			result->iFireDelay = asset->iFireDelay;
			result->iFireTimeAkimbo = asset->iFireTimeAkimbo;
			result->fireType = static_cast<target::weapFireType_t>(asset->fireType);
			result->turretFireType = static_cast<target::turretFireType_t>(asset->turretFireType);
			result->burstCount = asset->burstCount;
			result->targetAssistType = static_cast<target::targetAssistType_t>(asset->targetAssistType);
			result->targetAssistBehavior = static_cast<target::targetAssistBehavior_t>(asset->targetAssistBehavior);
			result->targetAssistRange = asset->targetAssistRange;
			result->targetAssistAngle = asset->targetAssistAngle;
			result->targetAssistLosOffsetForward = asset->targetAssistLosOffsetForward;
			result->targetAssistLosOffsetRight = asset->targetAssistLosOffsetRight;
			result->targetAssistLosOffsetUp = asset->targetAssistLosOffsetUp;
			result->targetAssistOnlyAvailableInAds = asset->targetAssistOnlyAvailableInAds;
			result->reloadType = static_cast<target::ReloadType>(asset->reloadType);
			result->burstFireCooldown = asset->burstFireCooldown;
			result->iReticleCenterSize = asset->iReticleCenterSize;
			result->iReticleSideSize = asset->iReticleSideSize;
			result->iReticleMinOfs = asset->iReticleMinOfs;
			result->reticleCenterPulse = asset->reticleCenterPulse;
			result->iReticleShakeDuration = asset->iReticleShakeDuration;
			result->iReticleSettleDuration = asset->iReticleSettleDuration;
			result->iReticleNumBulletsToRapidFire = asset->iReticleNumBulletsToRapidFire;
			result->activeReticleType = static_cast<target::activeReticleType_t>(asset->activeReticleType);
			result->useTurretViewmodelAnims = asset->useTurretViewmodelAnims;
			result->useTurret3pIK = asset->useTurret3pIK;
			result->turret3pAnimType = static_cast<target::turret3pAnimType_t>(asset->turret3pAnimType);
			result->turretFireAnimMinTime = asset->turretFireAnimMinTime;
			std::ranges::copy(asset->vStandOfs, result->vStandOfs);
			std::ranges::copy(asset->vStandOfsRot, result->vStandOfsRot);
			std::ranges::copy(asset->vStandOfsRotPivot, result->vStandOfsRotPivot);
			std::ranges::copy(asset->vStandMove, result->vStandMove);
			std::ranges::copy(asset->vStandRot, result->vStandRot);
			std::ranges::copy(asset->strafeMove, result->strafeMove);
			std::ranges::copy(asset->strafeRot, result->strafeRot);
			result->hipOffsetLerpType = static_cast<target::AdsOffsetInterpolationType>(asset->hipOffsetLerpType);
			std::ranges::copy(asset->vDuckedOfs, result->vDuckedOfs);
			std::ranges::copy(asset->vDuckedOfsRot, result->vDuckedOfsRot);
			std::ranges::copy(asset->vDuckedOfsRotPivot, result->vDuckedOfsRotPivot);
			std::ranges::copy(asset->vDuckedMove, result->vDuckedMove);
			std::ranges::copy(asset->vDuckedRot, result->vDuckedRot);
			std::ranges::copy(asset->vProneOfs, result->vProneOfs);
			std::ranges::copy(asset->vProneMove, result->vProneMove);
			std::ranges::copy(asset->vProneRot, result->vProneRot);
			result->adsForwardOffset = asset->adsForwardOffset;
			result->adsRoll = asset->adsRoll;
			result->fPosMoveRate = asset->fPosMoveRate;
			result->fPosProneMoveRate = asset->fPosProneMoveRate;
			result->fStandMoveMinSpeed = asset->fStandMoveMinSpeed;
			result->fDuckedMoveMinSpeed = asset->fDuckedMoveMinSpeed;
			result->fProneMoveMinSpeed = asset->fProneMoveMinSpeed;
			result->fPosRotRate = asset->fPosRotRate;
			result->fPosProneRotRate = asset->fPosProneRotRate;
			result->fDuckedOfsRotRate = asset->fDuckedOfsRotRate;
			result->fStandRotMinSpeed = asset->fStandRotMinSpeed;
			result->fDuckedRotMinSpeed = asset->fDuckedRotMinSpeed;
			result->fProneRotMinSpeed = asset->fProneRotMinSpeed;
			result->fReticleShakeMagnitude = asset->fReticleShakeMagnitude;
			result->fReticleRapidFireMultiplier = asset->fReticleRapidFireMultiplier;
			result->hideWarningIcons = asset->hideWarningIcons;
			result->warningIconsDelay = asset->warningIconsDelay;
			result->ammoCounterClip = static_cast<target::ammoCounterClipType_t>(asset->ammoCounterClip);
			result->iStartAmmo = asset->iStartAmmo;
			result->iMaxAmmo = asset->iMaxAmmo;
			result->shotCount = asset->shotCount;
			result->iSharedAmmoCapIndex = -1;
			result->iSharedAmmoCap = asset->iSharedAmmoCap;
			result->iAmmoUsedPerShot = asset->iAmmoUsedPerShot;
			result->iMeleeDamage = asset->iMeleeDamage;
			result->iMeleeCountToFinisher = asset->iMeleeCountToFinisher;
			result->hasMeleeFinisher = asset->hasMeleeFinisher;
			result->autoAimRange = asset->autoAimRange;
			result->aimAssistRange = asset->aimAssistRange;
			result->aimAssistRangeAds = asset->aimAssistRangeAds;
			result->aimAssistPitchSlowdown = asset->aimAssistPitchSlowdown;
			result->aimAssistPitchSlowdownAds = asset->aimAssistPitchSlowdownAds;
			result->aimAssistYawSlowdown = asset->aimAssistYawSlowdown;
			result->aimAssistYawSlowdownAds = asset->aimAssistYawSlowdownAds;
			result->aimAssistLockonStrength = asset->aimAssistLockonStrength;
			result->enemyCrosshairRange = asset->enemyCrosshairRange;
			result->sprintDurationScale = asset->sprintDurationScale;
			result->sprintRestoreDelay = asset->sprintRestoreDelay;
			result->overlayInterface = static_cast<target::WeapOverlayInteface_t>(asset->overlayInterface);
			result->fAdsBobFactor = asset->fAdsBobFactor;
			result->fAdsViewBobMult = asset->fAdsViewBobMult;
			result->fAdsGunBobPitchScale = asset->fAdsGunBobPitchScale;
			result->fAdsGunBobTiltPitchScale = asset->fAdsGunBobTiltPitchScale;
			result->fAdsGunBobTiltYawScale = asset->fAdsGunBobTiltYawScale;
			result->fAdsGunBobTiltRollScale = asset->fAdsGunBobTiltRollScale;
			result->fAdsGunBobTiltBulletDirScale = asset->fAdsGunBobTiltBulletDirScale;
			result->fAdsGunBobTiltOffset = asset->fAdsGunBobTiltOffset;
			result->fAdsGunBobCrouchFactor = asset->fAdsGunBobCrouchFactor;
			result->fHipSpreadStandMin = asset->fHipSpreadStandMin;
			result->fHipSpreadDuckedMin = asset->fHipSpreadDuckedMin;
			result->fHipSpreadProneMin = asset->fHipSpreadProneMin;
			result->hipSpreadSprintMin = asset->hipSpreadSprintMin;
			result->hipSpreadInAirMin = asset->hipSpreadInAirMin;
			result->hipSpreadStandMax = asset->hipSpreadStandMax;
			result->hipSpreadDuckedMax = asset->hipSpreadDuckedMax;
			result->hipSpreadProneMax = asset->hipSpreadProneMax;
			result->hipSpreadSprintMax = asset->hipSpreadSprintMax;
			result->fHipSpreadDecayRate = asset->fHipSpreadDecayRate;
			result->fHipSpreadFireAdd = asset->fHipSpreadFireAdd;
			result->fHipSpreadTurnAdd = asset->fHipSpreadTurnAdd;
			result->fHipSpreadMoveAdd = asset->fHipSpreadMoveAdd;
			result->fHipSpreadDuckedDecay = asset->fHipSpreadDuckedDecay;
			result->fHipSpreadProneDecay = asset->fHipSpreadProneDecay;
			result->hipSpreadSprintDecay = asset->hipSpreadSprintDecay;
			result->hipSpreadInAirDecay = asset->hipSpreadInAirDecay;
			result->fHipReticleSidePos = asset->fHipReticleSidePos;
			result->fAdsIdleAmount = asset->fAdsIdleAmount;
			result->fHipIdleAmount = asset->fHipIdleAmount;
			result->adsIdleSpeed = asset->adsIdleSpeed;
			result->hipIdleSpeed = asset->hipIdleSpeed;
			result->fIdleCrouchFactor = asset->fIdleCrouchFactor;
			result->fIdleProneFactor = asset->fIdleProneFactor;
			result->fViewMaxPitch = asset->fViewMaxPitch;
			result->fViewMaxYaw = asset->fViewMaxYaw;
			result->adsIdleLerpStartTime = asset->adsIdleLerpStartTime;
			result->adsIdleLerpTime = asset->adsIdleLerpTime;
			result->useUninterruptedAdsIdleMotion = asset->useUninterruptedAdsIdleMotion;
			result->disableInputDrivenViewReturnDampening = asset->disableInputDrivenViewReturnDampening;
			result->slideSpreadMin = asset->slideSpreadMin;
			result->slideSpreadMax = asset->slideSpreadMax;
			result->slideSpreadDecayRate = asset->slideSpreadDecayRate;
			result->slideSpreadFireAdd = asset->slideSpreadFireAdd;
			result->slideSpreadTurnAdd = asset->slideSpreadTurnAdd;
			result->adsFireAnimFrac = asset->adsFireAnimFrac;
			result->fireTimerLerpToAdsScale = asset->fireTimerLerpToAdsScale;
			result->alwaysFireAtMaxRangeInAds = asset->alwaysFireAtMaxRangeInAds;
			result->adsAlignEnabled = asset->adsAlignEnabled;
			result->disableTagAlignX = asset->disableTagAlignX;
			std::ranges::copy(asset->adsAlignOffset, result->adsAlignOffset);
			result->adsAlignOffsetLerpType = static_cast<target::AdsOffsetInterpolationType>(asset->adsAlignOffsetLerpType);
			result->adsAlignLerpType = static_cast<target::AdsOffsetInterpolationType>(asset->adsAlignLerpType);
			result->adsMovementAnimLerpStart = asset->adsMovementAnimLerpStart;
			result->adsMovementAnimLerpEnd = asset->adsMovementAnimLerpEnd;
			result->dualWieldViewModelOffset = asset->dualWieldViewModelOffset;
			result->fScopeDriftDelay = asset->fScopeDriftDelay;
			result->fScopeDriftLerpInTime = asset->fScopeDriftLerpInTime;
			result->fScopeDriftSteadyTime = asset->fScopeDriftSteadyTime;
			result->fScopeDriftLerpOutTime = asset->fScopeDriftLerpOutTime;
			result->fScopeDriftSteadyFactor = asset->fScopeDriftSteadyFactor;
			result->fScopeDriftUnsteadyFactor = asset->fScopeDriftUnsteadyFactor;
			result->killIconRatio = static_cast<target::weaponIconRatioType_t>(asset->killIconRatio);
			result->iReloadAmmoAdd = asset->iReloadAmmoAdd;
			result->iReloadStartAdd = asset->iReloadStartAdd;
			result->reloadTwoRound = asset->reloadTwoRound;
			result->ammoDropStockMin = asset->ammoDropStockMin;
			result->ammoDropClipPercentMin = asset->ammoDropClipPercentMin;
			result->ammoDropClipPercentMax = asset->ammoDropClipPercentMax;
			result->cameraShakeScale = asset->cameraShakeScale;
			result->cameraShakeDuration = asset->cameraShakeDuration;
			result->cameraShakeRadius = asset->cameraShakeRadius;
			result->iExplosionRadius = asset->iExplosionRadius;
			result->iExplosionRadiusMin = asset->iExplosionRadiusMin;
			result->iExplosionForceRadius = asset->iExplosionForceRadius;
			result->iExplosionInnerDamage = asset->iExplosionInnerDamage;
			result->iExplosionOuterDamage = asset->iExplosionOuterDamage;
			result->bulletExplDmgMultMin = asset->bulletExplDmgMultMin;
			result->bulletExplDmgMult = asset->bulletExplDmgMult;
			result->iProjectileSpeed = asset->iProjectileSpeed;
			result->iProjectileSpeedUp = asset->iProjectileSpeedUp;
			result->iProjectileSpeedForward = asset->iProjectileSpeedForward;
			result->iProjectileActivateDist = asset->iProjectileActivateDist;
			result->iProjectileDetonationRadius = asset->iProjectileDetonationRadius;
			result->projLifetime = asset->projLifetime;
			std::ranges::copy(asset->vProjectileColor, result->vProjectileColor);
			result->guidedMissileType = static_cast<target::guidedMissileType_t>(asset->guidedMissileType);
			result->maxSteeringAccel = asset->maxSteeringAccel;
			result->projIgnitionDelay = asset->projIgnitionDelay;
			result->fAdsAimPitch = asset->fAdsAimPitch;
			result->adsInCrosshairAlphaStart = asset->adsInCrosshairAlphaStart;
			result->adsInCrosshairAlphaEnd = asset->adsInCrosshairAlphaEnd;
			result->adsOutCrosshairAlphaStart = asset->adsOutCrosshairAlphaStart;
			result->adsOutCrosshairAlphaEnd = asset->adsOutCrosshairAlphaEnd;
			result->fAdsSpread = asset->fAdsSpread;
			result->fAdsSpreadNVG = asset->fAdsSpreadNVG;
			result->adsSpreadStartFrac = asset->adsSpreadStartFrac;
			result->adsSpreadEndFrac = asset->adsSpreadEndFrac;
			result->hipStartingGunKickPercent = asset->hipStartingGunKickPercent;
			result->hipStartingViewKickPercent = asset->hipStartingViewKickPercent;
			result->adsStartingKickBullets = asset->adsStartingKickBullets;
			result->adsStartingGunKickPercent = asset->adsStartingGunKickPercent;
			result->adsStartingViewKickPercent = asset->adsStartingViewKickPercent;
			result->hipEndingGunKickPercent = asset->hipEndingGunKickPercent;
			result->hipEndingViewKickPercent = asset->hipEndingViewKickPercent;
			result->adsEndingKickBullets = asset->adsEndingKickBullets;
			result->adsEndingGunKickPercent = asset->adsEndingGunKickPercent;
			result->adsEndingViewKickPercent = asset->adsEndingViewKickPercent;
			result->adsGunTiltOffset = asset->adsGunTiltOffset;
			result->hipGunTiltYawFactor = asset->hipGunTiltYawFactor;
			result->hipGunTiltRollFactor = asset->hipGunTiltRollFactor;
			result->hipGunTiltOffset = asset->hipGunTiltOffset;

			auto& vk = result->viewKick[0];
			vk.useNewViewKick = asset->useNewViewKick;
			vk.useAngularViewKick = asset->useAngularViewKick;
			vk.unknown4 = 1.0f;
			vk.unknown8 = 1.0f;
			std::ranges::copy(asset->hipAngularViewKickDir, vk.hipAngularViewKickDir);
			std::ranges::copy(asset->hipAngularViewKickDev, vk.hipAngularViewKickDev);
			std::ranges::copy(asset->hipAngularViewKickStrengthMin, vk.hipAngularViewKickStrengthMin);
			std::ranges::copy(asset->hipAngularViewKickStrengthMax, vk.hipAngularViewKickStrengthMax);
			std::ranges::copy(asset->hipAngularViewKickPitchScale, vk.hipAngularViewKickPitchScale);
			std::ranges::copy(asset->adsAngularViewKickDir, vk.adsAngularViewKickDir);
			std::ranges::copy(asset->adsAngularViewKickDev, vk.adsAngularViewKickDev);
			std::ranges::copy(asset->adsAngularViewKickStrengthMin, vk.adsAngularViewKickStrengthMin);
			std::ranges::copy(asset->adsAngularViewKickStrengthMax, vk.adsAngularViewKickStrengthMax);
			std::ranges::copy(asset->adsAngularViewKickPitchScale, vk.adsAngularViewKickPitchScale);
			std::ranges::copy(asset->adsAngularViewKickBullet, vk.adsAngularViewKickBullet);
			std::ranges::copy(asset->adsAngularViewKickUseSet, vk.adsAngularViewKickUseSet);
			vk.hipViewKickReturnAccelScale = asset->hipViewKickReturnAccelScale;
			vk.adsViewKickReturnAccelScale = asset->adsViewKickReturnAccelScale;
			vk.hipViewKickReturnSpeedCurveScale = asset->hipViewKickReturnSpeedCurveScale;
			vk.adsViewKickReturnSpeedCurveScale = asset->adsViewKickReturnSpeedCurveScale;
			vk.unknown12C = 1000.0f;
			vk.unknown130 = 1900.0f;
			vk.kickAlignedInputScalar = asset->kickAlignedInputScalar;
			vk.kickOpposedInputScalar = asset->kickOpposedInputScalar;
			vk.viewKickMaintainFraction = asset->viewKickMaintainFraction;

			auto& gk = result->gunKick;
			gk.useNewGunKick = asset->useNewGunKick;
			gk.useAngularGunKick = asset->useAngularGunKick;
			gk.unknown4 = 1.0f;
			gk.unknown8 = 1.0f;
			std::ranges::copy(asset->hipAngularGunKickDir, gk.hipAngularGunKickDir);
			std::ranges::copy(asset->hipAngularGunKickDev, gk.hipAngularGunKickDev);
			std::ranges::copy(asset->hipAngularGunKickStrengthMin, gk.hipAngularGunKickStrengthMin);
			std::ranges::copy(asset->hipAngularGunKickStrengthMax, gk.hipAngularGunKickStrengthMax);
			std::ranges::copy(asset->hipAngularGunKickPitchScale, gk.hipAngularGunKickPitchScale);
			std::ranges::copy(asset->adsAngularGunKickDir, gk.adsAngularGunKickDir);
			std::ranges::copy(asset->adsAngularGunKickDev, gk.adsAngularGunKickDev);
			std::ranges::copy(asset->adsAngularGunKickStrengthMin, gk.adsAngularGunKickStrengthMin);
			std::ranges::copy(asset->adsAngularGunKickStrengthMax, gk.adsAngularGunKickStrengthMax);
			std::ranges::copy(asset->adsAngularGunKickPitchScale, gk.adsAngularGunKickPitchScale);
			std::ranges::copy(asset->adsAngularGunKickBullet, gk.adsAngularGunKickBullet);
			std::ranges::copy(asset->adsAngularGunKickUseSet, gk.adsAngularGunKickUseSet);
			gk.hipGunKickReturnAccelScale = asset->hipGunKickReturnAccelScale;
			gk.adsGunKickReturnAccelScale = asset->adsGunKickReturnAccelScale;
			gk.hipGunKickReturnSpeedCurveScale = asset->hipGunKickReturnSpeedCurveScale;
			gk.adsGunKickReturnSpeedCurveScale = asset->adsGunKickReturnSpeedCurveScale;
			gk.fAdsGunKickAccel = asset->fAdsGunKickAccel;
			gk.fAdsGunKickSpeedMax = asset->fAdsGunKickSpeedMax;
			gk.fAdsGunKickSpeedDecay = asset->fAdsGunKickSpeedDecay;
			gk.fAdsGunKickStaticDecay = asset->fAdsGunKickStaticDecay;
			gk.fHipGunKickAccel = asset->fHipGunKickAccel;
			gk.fHipGunKickSpeedMax = asset->fHipGunKickSpeedMax;
			gk.fHipGunKickSpeedDecay = asset->fHipGunKickSpeedDecay;
			gk.fHipGunKickStaticDecay = asset->fHipGunKickStaticDecay;
			result->hipSpreadStandMoveMax = asset->hipSpreadStandMoveMax;
			result->hipSpreadDuckedMoveMax = asset->hipSpreadDuckedMoveMax;
			result->hipSpreadProneMoveMax = asset->hipSpreadProneMoveMax;
			result->hipSpreadSprintMoveMax = asset->hipSpreadSprintMoveMax;
			result->hipSpreadInAirMoveMax = asset->hipSpreadInAirMoveMax;
			result->slideSpreadMoveMax = asset->slideSpreadMoveMax;
			result->heatAccumulationPerShot = asset->heatAccumulationPerShot;
			result->heatDissipationPerSecond = asset->heatDissipationPerSecond;
			result->heatSmokeStartThreshold = asset->heatSmokeStartThreshold;
			result->heatSmokeStopThreshold = asset->heatSmokeStopThreshold;
			result->heatIsOpenBolt = asset->heatIsOpenBolt;
			result->tracerStyle = static_cast<target::tracerStyle_t>(asset->tracerStyle);
			result->turretADSEnabled = asset->turretADSEnabled;
			result->turretADSTime = asset->turretADSTime;
			result->turretFov = asset->turretFov;
			result->turretFovADS = asset->turretFovADS;
			result->turretScopeZoomRate = asset->turretScopeZoomRate;
			result->turretScopeZoomMin = asset->turretScopeZoomMin;
			result->turretScopeZoomMax = asset->turretScopeZoomMax;
			result->turretOverheatPenalty = asset->turretOverheatPenalty;
			result->turretBarrelSpinSpeed = asset->turretBarrelSpinSpeed;
			result->turretBarrelSpinUpTime = asset->turretBarrelSpinUpTime;
			result->turretBarrelSpinDownTime = asset->turretBarrelSpinDownTime;
			result->missileConeSoundRadiusAtTop = asset->missileConeSoundRadiusAtTop;
			result->missileConeSoundRadiusAtBase = asset->missileConeSoundRadiusAtBase;
			result->missileConeSoundHeight = asset->missileConeSoundHeight;
			result->missileConeSoundOriginOffset = asset->missileConeSoundOriginOffset;
			result->missileConeSoundVolumescaleAtCore = asset->missileConeSoundVolumescaleAtCore;
			result->missileConeSoundVolumescaleAtEdge = asset->missileConeSoundVolumescaleAtEdge;
			result->missileConeSoundVolumescaleCoreSize = asset->missileConeSoundVolumescaleCoreSize;
			result->missileConeSoundPitchAtTop = asset->missileConeSoundPitchAtTop;
			result->missileConeSoundPitchAtBottom = asset->missileConeSoundPitchAtBottom;
			result->missileConeSoundPitchTopSize = asset->missileConeSoundPitchTopSize;
			result->missileConeSoundPitchBottomSize = asset->missileConeSoundPitchBottomSize;
			result->missileConeSoundCrossfadeTopSize = asset->missileConeSoundCrossfadeTopSize;
			result->missileConeSoundCrossfadeBottomSize = asset->missileConeSoundCrossfadeBottomSize;
			result->meleeOverrideValues = asset->meleeOverrideValues;
			result->aim_automelee_lerp = asset->aim_automelee_lerp;
			result->aim_automelee_maxPitchMovement = asset->aim_automelee_maxPitchMovement;
			result->aim_automelee_maxYawMovement = asset->aim_automelee_maxYawMovement;
			result->player_meleeHeight = asset->player_meleeHeight;
			result->player_meleeWidth = asset->player_meleeWidth;
			result->transientBaseViewFlags = asset->transientBaseViewFlags;
			result->transientBaseWorldFlags = asset->transientBaseWorldFlags;
			result->hasAnyTransientModels = asset->hasAnyTransientModels;
			result->blendFireAnimations = asset->blendFireAnimations;
			result->sharedAmmo = asset->sharedAmmo;
			result->inheritsPerks = asset->inheritsPerks;
			result->unknown26C4 = asset->aimDownSight;
			result->unknown26C5 = asset->aimDownSight;
			result->unknown26C6 = asset->aimDownSight;
			result->unknown26CE = asset->aimDownSight;
			result->unknown26CF = true;
			result->crosshairColorChange = asset->crosshairColorChange;
			result->bRifleBullet = asset->bRifleBullet;
			result->armorPiercing = asset->armorPiercing;
			result->bBoltAction = asset->bBoltAction;
			result->aimDownSight = asset->aimDownSight;
			result->canHoldBreath = asset->canHoldBreath;
			result->meleeOnly = asset->meleeOnly;
			result->bRechamberWhileAds = asset->bRechamberWhileAds;
			result->reloadWhileAds = asset->reloadWhileAds;
			result->noAmmoPickup = asset->noAmmoPickup;
			result->cancelAutoHolsterWhenEmpty = asset->cancelAutoHolsterWhenEmpty;
			result->flipKillIcon = asset->flipKillIcon;
			result->bNoPartialReload = asset->bNoPartialReload;
			result->blurSceneAdsInFraction = asset->blurSceneAdsInFraction;
			result->blurSceneAdsOutFraction = asset->blurSceneAdsOutFraction;
			result->altModeSameWeapon = asset->altModeSameWeapon;
			result->playAltGesturesForOffhandWeapons = asset->playAltGesturesForOffhandWeapons;
			result->turretBarrelSpinEnabled = asset->turretBarrelSpinEnabled;
			result->missileConeSoundEnabled = asset->missileConeSoundEnabled;
			result->missileConeSoundPitchshiftEnabled = asset->missileConeSoundPitchshiftEnabled;
			result->missileConeSoundCrossfadeEnabled = asset->missileConeSoundCrossfadeEnabled;
			result->offhandHoldIsCancelable = asset->offhandHoldIsCancelable;
			result->doNotAllowAttachmentsToOverrideSpread = asset->doNotAllowAttachmentsToOverrideSpread;
			result->useScopeDrift = asset->useScopeDrift;
			result->jumpSpread = asset->jumpSpread;
			result->useDualFOV = asset->useDualFOV;
			result->showViewModelInDualFOV = asset->showViewModelInDualFOV;
			result->syncedFOVInDualFOV = asset->syncedFOVInDualFOV;
			result->hasAnimPackageTable = asset->szXAnims != nullptr;
			result->enableWeaponInspect = asset->enableWeaponInspect || (asset->szXAnims != nullptr && asset->weapClass != WEAPCLASS_ITEM && asset->weapClass != WEAPCLASS_GRENADE && asset->weapClass != WEAPCLASS_NONE);
			result->enableWeaponInspectEmpty = result->enableWeaponInspect;
			result->chargeFireAtMaxDamageMultiplier = asset->chargeFireAtMaxDamageMultiplier;
			result->chargeMeterEffectBoneCount = asset->chargeMeterEffectBoneCount;
			result->chargeHudReveal = asset->chargeHudReveal;
			result->slot = static_cast<target::WeaponSlot>(asset->slot);
			result->maxTargetAngle = asset->maxTargetAngle;
			result->spaceshipSecondaryWeapon = asset->spaceshipSecondaryWeapon;
			result->impulseFieldRadius = asset->impulseFieldRadius;
			result->impulseFieldInitialSpeed = asset->impulseFieldInitialSpeed;
			result->impulseFieldMaxSpeed = asset->impulseFieldMaxSpeed;
			result->impulseFieldAcceleration = asset->impulseFieldAcceleration;
			result->impulseFieldInAirImpulseMultiplier = asset->impulseFieldInAirImpulseMultiplier;
			result->impulseFieldInAirImpulseMultiplierInterpTime = asset->impulseFieldInAirImpulseMultiplierInterpTime;
			result->impulseFieldSlideMultiplier = asset->impulseFieldSlideMultiplier;
			result->impulseFieldSlideMultiplierInterpTime = asset->impulseFieldSlideMultiplierInterpTime;
			result->impulseFieldIsPush = asset->impulseFieldIsPush;
			result->impulseFieldAffectsFriendlies = asset->impulseFieldAffectsFriendlies;
			result->impulseFieldAffectsSelf = asset->impulseFieldAffectsSelf;
			result->impulseFieldAffectsProne = asset->impulseFieldAffectsProne;
			result->regenerationEnabled = asset->regenerationEnabled;
			result->regenerationTimeMs = asset->regenerationTimeMs;
			result->regenerationAddTimeMs = asset->regenerationAddTimeMs;
			result->regenerationAmount = asset->regenerationAmount;
			result->reactiveEmitterDelay = asset->reactiveEmitterDelay;
			result->grenadeDangerIconDistance = asset->grenadeDangerIconDistance;
			result->bulletDirGunAngleModifierIdleHip = asset->bulletDirGunAngleModifierIdleHip;
			result->bulletDirGunAngleModifierIdleAds = asset->bulletDirGunAngleModifierIdleAds;
			result->bulletDirGunAngleModifierGunKickHip = asset->bulletDirGunAngleModifierGunKickHip;
			result->bulletDirGunAngleModifierGunKickAds = asset->bulletDirGunAngleModifierGunKickAds;
			result->bulletDirGunAngleModifierGunTiltHip = asset->bulletDirGunAngleModifierGunTiltHip;
			result->bulletDirGunAngleModifierGunTiltAds = asset->bulletDirGunAngleModifierGunTiltAds;
			result->viewClampPitchCatchUpTimeSec = asset->viewClampPitchCatchUpTimeSec;
			result->viewClampYawCatchUpTimeSec = asset->viewClampYawCatchUpTimeSec;
			result->mountTopEnable = asset->mountTopEnable;
			result->mountTopYawClamp = asset->mountTopYawClamp;
			result->mountTopYawMax = asset->mountTopYawMax;
			result->mountTopGunKickScale = asset->mountTopGunKickScale;
			result->mountTopViewKickScale = asset->mountTopViewKickScale;
			result->mountTopEnterDurationMs = asset->mountTopEnterDurationMs;
			result->mountTopExitDurationMs = asset->mountTopExitDurationMs;
			result->mountTopEdgeToEyeDistanceForward = asset->mountTopEdgeToEyeDistanceForward;
			result->mountTopEdgeToEyeDistanceAbove = asset->mountTopEdgeToEyeDistanceAbove;
			result->mountSideRoll = asset->mountSideRoll;
			result->mountSideRollStartFrac = asset->mountSideRollStartFrac;
			result->mountSideRollEndFrac = asset->mountSideRollEndFrac;
			result->mountSideGunKickScale = asset->mountSideGunKickScale;
			result->mountSideViewKickScale = asset->mountSideViewKickScale;
			result->mountSideEnterDurationMs = asset->mountSideEnterDurationMs;
			result->mountSideExitDurationMs = asset->mountSideExitDurationMs;
			result->mountSideEdgeToEyeDistanceForward = asset->mountSideEdgeToEyeDistanceForward;
			result->mountSideEdgeToEyeDistanceAbove = asset->mountSideEdgeToEyeDistanceAbove;
			result->adsFireMotionBlur = asset->adsFireMotionBlur;
			result->adsFireMotionBlurDurationMs = asset->adsFireMotionBlurDurationMs;
			result->adsFireMotionBlurDecayExponent = asset->adsFireMotionBlurDecayExponent;
			result->hipFireMotionBlur = asset->hipFireMotionBlur;
			result->hipFireMotionBlurDurationMs = asset->hipFireMotionBlurDurationMs;
			result->hipFireMotionBlurDecayExponent = asset->hipFireMotionBlurDecayExponent;
			result->adsCameraShakeRotationScale = asset->adsCameraShakeRotationScale;
			result->adsCameraShakeTranslationScale = asset->adsCameraShakeTranslationScale;
		}

		target::XModel** convert_model_variations(XModel** models, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!models || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::XModel*>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i] = xmodel::reference(models[i], allocator);
			}
			return result;
		}

		target::WeaponAttachmentTunables* convert_tunables(const WeaponAttachment* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::WeaponAttachmentTunables>();
			result->unknown0 = allocator.allocate<target::AttBlob<0x20>>();
			result->unknown8 = allocator.allocate<target::AttScaleTunable>();
			std::ranges::fill(result->unknown8->scales, 1.0f);
			if (asset->adsSettings)
			{
				result->unknown10 = allocator.allocate<target::AttBlob<0x10>>();
			}
			if (asset->adsSettingsMain)
			{
				result->unknown20 = allocator.allocate<target::AttBlob<0x10>>();
			}
			return result;
		}

		target::AttSight* convert_sight(const AttSight* asset, utils::memory::allocator& allocator)
		{
			if (!asset)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::AttSight>();
			result->blurSceneAdsInFraction = asset->blurSceneAdsInFraction;
			result->blurSceneAdsOutFraction = asset->blurSceneAdsOutFraction;
			result->adsSmoothFade = asset->adsSmoothFade;
			result->adsSmoothFadeInBegin = asset->adsSmoothFadeInBegin;
			result->adsSmoothFadeInEnd = asset->adsSmoothFadeInEnd;
			result->adsSmoothFadeOutBegin = asset->adsSmoothFadeOutBegin;
			result->adsSmoothFadeOutEnd = asset->adsSmoothFadeOutEnd;
			result->aimDownSight = asset->aimDownSight;
			result->adsFire = asset->adsFire;
			result->rechamberWhileAds = asset->rechamberWhileAds;
			result->noAdsWhenMagEmpty = asset->noAdsWhenMagEmpty;
			result->hideRailWithThisScope = asset->hideRailWithThisScope;
			result->forceIronSightDown = asset->forceIronSightDown;
			result->useScopeDrift = asset->useScopeDrift;
			result->useDualFOV = asset->useDualFOV;
			result->showViewModelInDualFOV = asset->showViewModelInDualFOV;
			result->syncedFOVInDualFOV = asset->syncedFOVInDualFOV;
			result->blockNVGADS = asset->blockNVGADS;
			result->unknown28 = 0;

			result->scopeLensInnerDisk = asset->scopeLensInnerDisk;
			result->scopeLensInnerDiskMag = asset->scopeLensInnerDiskMag;
			result->scopeLensOuterRing = asset->scopeLensOuterRing;
			result->scopeLensOuterRingMag = asset->scopeLensOuterRingMag;
			result->scopeLensRadius = asset->scopeLensRadius;
			result->scopeLensColorRed = asset->scopeLensColorRed;
			result->scopeLensColorGreen = asset->scopeLensColorGreen;
			result->scopeLensColorBlue = asset->scopeLensColorBlue;
			result->scopeLensBrightness = asset->scopeLensBrightness;
			result->scopeLensFadeStart = asset->scopeLensFadeStart;
			result->scopeLensFadeEnd = asset->scopeLensFadeEnd;

			if (asset->useDualFOV)
			{
				static constexpr float dual_fov_lens[8] = {
					4.0f, 0.6f, 0.4f, 0.0f, 0.0f, 0.81f, 0.008f, 0.85f
				};
				std::ranges::copy(dual_fov_lens, result->unknown58);
			}

			result->scopeEyeRelief_focusDistance = asset->scopeEyeRelief_focusDistance;
			result->scopeEyeRelief_focuseUVScale = asset->scopeEyeRelief_focuseUVScale;
			result->scopeEyeRelief_outOfFocusDistance = asset->scopeEyeRelief_outOfFocusDistance;
			result->scopeEyeRelief_outOfFocuseUVScale = asset->scopeEyeRelief_outOfFocuseUVScale;
			result->scopeEyeRelief_idleMovementScale = asset->scopeEyeRelief_idleMovementScale;
			result->scopeEyeRelief_fullSpeedMovementScale = asset->scopeEyeRelief_fullSpeedMovementScale;
			result->scopeEyeRelief_maxMovement = asset->scopeEyeRelief_maxMovement;
			result->scopeEyeRelief_hipMovementScale = asset->scopeEyeRelief_hipMovementScale;
			result->scopeEyeRelief_hipMaxMovement = asset->scopeEyeRelief_hipMaxMovement;

			result->unknown9C[0] = 3.0f;
			result->unknown9C[1] = 1.0f;

			result->scopeEyeRelief_idleSway_freq = asset->scopeEyeRelief_idleSway_freq;
			result->scopeEyeRelief_idleSway_movement = asset->scopeEyeRelief_idleSway_movement;
			result->scopeEyeRelief_fullSpeedSway_freq = asset->scopeEyeRelief_fullSpeedSway_freq;
			result->scopeEyeRelief_fullSpeedSway_movement = asset->scopeEyeRelief_fullSpeedSway_movement;
			return result;
		}

		target::AttADSSettings* convert_ads_settings(const AttADSSettings* asset, utils::memory::allocator& allocator)
		{
			if (!asset)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::AttADSSettings>();
			result->adsSpread = asset->adsSpread;
			result->adsSpreadStartFrac = asset->adsSpreadStartFrac;
			result->adsSpreadEndFrac = asset->adsSpreadEndFrac;
			result->adsAimPitch = asset->adsAimPitch;
			result->adsTransInTime = asset->adsTransInTime;
			result->adsTransOutTime = asset->adsTransOutTime;
			result->adsTransInToOutTime = asset->adsTransInToOutTime;
			result->adsTransOutToInTime = asset->adsTransOutToInTime;
			result->adsReloadTransTime = asset->adsReloadTransTime;
			result->adsInCrosshairAlphaStart = asset->adsInCrosshairAlphaStart;
			result->adsInCrosshairAlphaEnd = asset->adsInCrosshairAlphaEnd;
			result->adsOutCrosshairAlphaStart = asset->adsOutCrosshairAlphaStart;
			result->adsOutCrosshairAlphaEnd = asset->adsOutCrosshairAlphaEnd;
			result->zoomSettings = convert_zoom_settings(asset->zoomSettings);
			result->adsFovLerpTime = asset->adsFovLerpTime;
			result->adsBobFactor = asset->adsBobFactor;
			result->adsViewBobMult = asset->adsViewBobMult;
			result->adsFireRateScale = asset->adsFireRateScale;
			result->adsDamageRangeScale = asset->adsDamageRangeScale;
			result->adsFireAnimFrac = asset->adsFireAnimFrac;
			result->fireTimerLerpToAdsScale = asset->fireTimerLerpToAdsScale;
			result->alwaysFireAtMaxRangeInAds = asset->alwaysFireAtMaxRangeInAds;
			result->adsAlignEnabled = asset->adsAlignEnabled;
			result->disableTagAlignX = asset->disableTagAlignX || (asset->adsAlignOffset[0] != 0.0f);
			result->adsAlignOffsetLerpType = static_cast<target::AdsOffsetInterpolationType>(asset->adsAlignOffsetLerpType);
			result->adsAlignLerpType = static_cast<target::AdsOffsetInterpolationType>(asset->adsAlignLerpType);
			return result;
		}

		target::ReticleDef* reticle_reference(const ReticleDef* reticle, utils::memory::allocator& allocator)
		{
			if (!reticle || !reticle->name)
			{
				return nullptr;
			}

			static std::unordered_set<std::string> dumped;
			if (dumped.emplace(reticle->name).second)
			{
				if (const auto loaded = static_cast<const ReticleDef*>(db_find_asset(ASSET_TYPE_RETICLE, reticle->name)))
				{
					utils::memory::allocator local_alloc;
					const auto out = local_alloc.allocate<target::ReticleDef>();
					out->name = target::xhash_named(loaded->name);
					out->widgetName = non_null_string(loaded->widgetName);
					out->secondaryWidgetName = non_null_string(loaded->secondaryWidgetName);
					out->offsetFromTag = loaded->offsetFromTag;
					out->secondaryOffsetFromTag = loaded->secondaryOffsetFromTag;
					out->primaryDefaultScale = loaded->primaryDefaultScale;
					out->secondaryDefaultScale = loaded->secondaryDefaultScale;
					out->naturalDistance = loaded->naturalDistance;
					out->minReticleScale = loaded->minReticleScale;
					out->maxReticleScale = loaded->maxReticleScale;
					out->naturalFOV = loaded->naturalFOV;
					out->lockReticleToTag = loaded->lockReticleToTag;
					out->secondaryLockReticleToTag = loaded->secondaryLockReticleToTag;
					out->scaleWithFOV = loaded->scaleWithFOV;
					out->primaryAffectedByEMP = loaded->primaryAffectedByEMP;
					out->secondaryAffectedByEMP = loaded->secondaryAffectedByEMP;
					out->previewImage = "";
					target::reticle_def::dump(out);
					add_csv_row("reticle", loaded->name);
				}
			}

			return named_reference<target::ReticleDef>(reticle->name, allocator);
		}

		target::AttADSOverlay* convert_att_ads_overlay(const AttADSOverlay* asset, const bool use_dual_fov, const char* name, utils::memory::allocator& allocator)
		{
			if (!asset)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::AttADSOverlay>();
			convert_overlay(asset->overlay, result->overlay, allocator);
			if (use_dual_fov && (!result->overlay.visionSetName || !*result->overlay.visionSetName))
			{
				result->overlay.visionSetName = "vision/scope_default.vision";
				result->overlay.visionSetADSFraction = 0.2f;
				result->overlay.visionSetBlendInTimeMs = 200;
				result->overlay.visionSetBlendOutTimeMs = 200;
			}
			if (asset->hybridScopeAttachment)
			{
				ZONETOOL_WARNING("attachment \"%s\": hybridScopeAttachment is not converted", name);
			}
			result->hybridScope1To2FovTransBegin = asset->hybridScope1To2FovTransBegin;
			result->hybridScope1To2FovTransEnd = asset->hybridScope1To2FovTransEnd;
			result->hybridScope2To1FovTransBegin = asset->hybridScope2To1FovTransBegin;
			result->hybridScope2To1FovTransEnd = asset->hybridScope2To1FovTransEnd;
			result->hybridScope1To2ScopeFadeTransBegin = asset->hybridScope1To2ScopeFadeTransBegin;
			result->hybridScope1To2ScopeFadeTransEnd = asset->hybridScope1To2ScopeFadeTransEnd;
			result->hybridScope2To1ScopeFadeTransBegin = asset->hybridScope2To1ScopeFadeTransBegin;
			result->hybridScope2To1ScopeFadeTransEnd = asset->hybridScope2To1ScopeFadeTransEnd;
			result->hybridScope1ShowHipGlassWhenInactive = asset->hybridScope1ShowHipGlassWhenInactive;
			result->hybridScope2ShowHipGlassWhenInactive = asset->hybridScope2ShowHipGlassWhenInactive;
			result->hybridToggle = asset->hybridToggle;
			result->thermalScope = asset->thermalScope;
			result->thermalToggle = asset->thermalToggle;
			return result;
		}

		target::AttGeneral* convert_att_general(const AttGeneral* asset, utils::memory::allocator& allocator)
		{
			if (!asset)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::AttGeneral>();
			result->boltAction = asset->boltAction;
			result->inheritsPerks = asset->inheritsPerks;
			result->reticleSpin45 = asset->reticleSpin45;
			result->adsShouldShowCrosshair = asset->adsShouldShowCrosshair;
			result->enemyCrosshairRange = asset->enemyCrosshairRange;
			result->reticleType = static_cast<target::ReticleType>(asset->reticleType);
			result->reticleCenter = material::reference(asset->reticleCenter, allocator);
			result->reticleSide = material::reference(asset->reticleSide, allocator);
			result->reticleOnePiece = material::reference(asset->reticleOnePiece, allocator);
			result->reticleCenterSize = asset->reticleCenterSize;
			result->reticleSideSize = asset->reticleSideSize;
			result->szLUICrosshairWidget = non_null_string(asset->szLUICrosshairWidget);
			return result;
		}

		target::WeaponAttachment* convert_attachment(const WeaponAttachment* asset, utils::memory::allocator& allocator)
		{
			const auto name = allocator.duplicate_string("iw8_"s + asset->szInternalName);
			const auto result = allocator.allocate<target::WeaponAttachment>();
			result->name = target::xhash_named(name);
			result->szInternalName = name;
			result->szDisplayName = asset->szDisplayName;
			result->internalName = static_cast<scr_string_t>(SL_GetString(name));
			result->overrideCategoryName = asset->overrideCategoryName;
			result->tunables = convert_tunables(asset, allocator);
			result->type = static_cast<target::AttachmentType>(asset->type);
			result->unknownFC = -1000;
			result->fallbackWorldModel = xmodel::reference(asset->fallbackWorldModel, allocator);
			result->fallbackViewModel = xmodel::reference(asset->fallbackViewModel, allocator);
			result->numModelVariations = std::min(asset->numModelVariations, 1u);
			result->worldModelVariations = convert_model_variations(asset->worldModelVariations, result->numModelVariations, allocator);
			result->viewModelVariations = convert_model_variations(asset->viewModelVariations, result->numModelVariations, allocator);
			result->attachPoint = asset->attachPoint;
			result->numHideTags = asset->hideTags ? asset->numHideTags : 0;
			result->hideTags = copy_array(asset->hideTags, asset->numHideTags, allocator);
			result->numHideTagsNonViewModel = asset->hideTagsNonViewModel ? asset->numHideTagsNonViewModel : 0;
			result->hideTagsNonViewModel = copy_array(asset->hideTagsNonViewModel, asset->numHideTagsNonViewModel, allocator);
			result->numShowTags = asset->showTags ? asset->numShowTags : 0;
			result->showTags = copy_array(asset->showTags, asset->numShowTags, allocator);
			result->dynamicAttachmentType = static_cast<target::DynamicAttachmentType>(asset->dynamicAttachmentType);
			result->dynamicAttachmentAnimateSeq = asset->dynamicAttachmentAnimateSeq;
			if (asset->reticles && asset->numReticles)
			{
				result->numReticles = asset->numReticles;
				result->reticles = allocator.allocate_array<target::ReticleDef*>(asset->numReticles);
				for (auto i = 0u; i < asset->numReticles; i++)
				{
					result->reticles[i] = reticle_reference(asset->reticles[i], allocator);
				}
			}
			if (asset->altReticles && asset->numAltReticles)
			{
				result->numAltReticles = asset->numAltReticles;
				result->altReticles = allocator.allocate_array<target::ReticleDef*>(asset->numAltReticles);
				for (auto i = 0u; i < asset->numAltReticles; i++)
				{
					result->altReticles[i] = reticle_reference(asset->altReticles[i], allocator);
				}
			}
			result->sight = convert_sight(asset->sight, allocator);
			result->general = convert_att_general(asset->general, allocator);
			result->adsSettings = convert_ads_settings(asset->adsSettings, allocator);
			result->adsSettingsMain = convert_ads_settings(asset->adsSettingsMain, allocator);
			result->adsOverlay = convert_att_ads_overlay(asset->adsOverlay, asset->sight && asset->sight->useDualFOV, asset->szInternalName, allocator);
			result->disableWeaponInspect = asset->disableWeaponInspect;
			result->disableWeaponInspectEmpty = asset->disableWeaponInspect;
			result->unknown4D8 = 65.0f;
			result->unknown510 = 8.0f;
			result->unknown514 = -2.5f;
			result->unknown518 = -2.5f;
			result->unknown538 = 6;
			result->unknown53C = 1.0f;
			result->unknown54C = 1.0f;
			std::ranges::fill(result->unknown57C, -1.0f);
			result->unknown5C8 = 1.0f;
			result->unknown5E0 = 0x80000000;

			if (asset->numModelVariations > 1)
			{
				ZONETOOL_WARNING("attachment \"%s\": model variations 1 to %u are not converted", asset->szInternalName, asset->numModelVariations - 1);
			}
			return result;
		}

		void convert_attachment_slots(const WeaponCompleteDef* asset, target::WeaponCompleteDef* result, utils::memory::allocator& allocator)
		{
			for (const auto slot : {0, 1, 2, 3, 6, 9}) // receiver, barrel, stock, magazine, pistol grip, optic
			{
				const auto& list = asset->attachments[slot];
				if (!list.attachments || !list.attachmentCount)
				{
					continue;
				}

				auto& converted = result->attachments[slot];
				converted.numAttachments = list.attachmentCount;
				converted.attachments = allocator.allocate_array<target::WeaponAttachment*>(list.attachmentCount);
				for (auto i = 0u; i < list.attachmentCount; i++)
				{
					converted.attachments[i] = list.attachments[i] ? convert_attachment(list.attachments[i], allocator) : nullptr;
				}
			}
		}

		target::WeaponDef* convert_def(const WeaponCompleteDef* complete, const WeaponDef* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::WeaponDef>();
			result->szInternalName = complete->szInternalName;
			result->szModeName = non_null_string(asset->szModeName);
			result->unknown2A8 = "";
			result->szSharedAmmoCapName = non_null_string(asset->szSharedAmmoCapName);
			result->szUseHintString = non_null_string(asset->szUseHintString);
			result->dropHintString = non_null_string(asset->dropHintString);
			result->szScript = non_null_string(asset->szScript);
			convert_models(asset, result, allocator);
			result->szXAnims = animpackage::reference(asset->szXAnims, allocator);
			if (asset->szXAnimsRightHanded || asset->szXAnimsLeftHanded)
			{
				ZONETOOL_WARNING("weapon \"%s\": right and left handed anim packages are not converted", complete->szInternalName);
			}

			convert_damage_data(asset->damageInfo, result);
			convert_overlay(asset->overlay, result->overlay, allocator);
			convert_scalars(asset, result);
			static_assert(sizeof(SwaySettings) == sizeof(target::WeaponSwaySettings));
			std::memcpy(&result->swaySettings, &asset->swaySettings, sizeof(SwaySettings));
			result->swaySettings.adv.torsoGoalViewSpeedToMaxDeadzone_graph = rumble_graph_reference(asset->swaySettings.adv.torsoGoalViewSpeedToMaxDeadzone_graph, allocator);
			result->swaySettings.adv.gunGoalViewSpeedToOffset_graph = rumble_graph_reference(asset->swaySettings.adv.gunGoalViewSpeedToOffset_graph, allocator);
			if (!result->swaySettings.adv.torsoGoalViewSpeedToMaxDeadzone_graph || !result->swaySettings.adv.gunGoalViewSpeedToOffset_graph)
			{
				result->swaySettings.adv.enabled = false;
			}
			result->weapType = convert_weapon_type(asset, complete->szInternalName);
			result->weapClass = convert_weapon_class(asset, complete->szInternalName);
			result->playerAnimType = convert_player_anim_type(asset, complete->szInternalName);
			convert_move_scales(asset, result);
			convert_notetrack_maps(complete, asset, result, allocator);
			result->parallelBounce = copy_array(asset->parallelBounce, 64, allocator);
			result->perpendicularBounce = copy_array(asset->perpendicularBounce, 64, allocator);
			result->vfxPackage = vfx_package_reference(asset->vfxPackage, allocator);
			result->sfxPackage = sfx_package_reference(asset->sfxPackage, allocator);

			for (auto i = 0u; i < std::size(result->accuracyGraphs); i++)
			{
				result->accuracyGraphs[i] = convert_accuracy(asset->accuracyGraphName[i], complete->accuracyGraphKnotCount[i],
					complete->accuracyGraphKnots[i], allocator);
			}

			return result;
		}
		void convert_and_dump_vfx_package(const WeaponVFXPackage* package)
		{
			if (!package || !package->name)
			{
				return;
			}

			const auto loaded = static_cast<const WeaponVFXPackage*>(db_find_asset(ASSET_TYPE_VFX_PACKAGE, package->name));
			if (!loaded || !loaded->vfx)
			{
				ZONETOOL_WARNING("vfxpkg \"%s\": source asset is not loaded", package->name);
				return;
			}

			utils::memory::allocator allocator;
			const auto result = allocator.allocate<target::WeaponVFXPackage>();
			result->name = target::xhash_named(loaded->name);
			result->vfx = allocator.allocate<target::WeaponVFXPackageDefs>();

			static_assert(offsetof(WeaponVFXPackageDefs, worldEjectionPortSmokeEffect) + sizeof(FxCombinedDef) == 20 * sizeof(FxCombinedDef));
			const auto* src_effects = &loaded->vfx->viewFlashEffect;
			for (auto i = 0; i < 20; i++)
			{
				result->vfx->unknown0[i].particleSystemDef = vfx::reference(src_effects[i].particleSystemDef, allocator);
			}

			target::vfx_package::dump(result);
			add_csv_row("vfxpkg", loaded->name);
		}

		void convert_and_dump_sfx_package(const WeaponSFXPackage* package, const WeaponCompleteDef* weapon)
		{
			if (!package || !package->name)
			{
				return;
			}

			const auto loaded = static_cast<const WeaponSFXPackage*>(db_find_asset(ASSET_TYPE_SFX_PACKAGE, package->name));
			if (!loaded)
			{
				ZONETOOL_WARNING("sfxpkg \"%s\": source asset is not loaded", package->name);
				return;
			}

			utils::memory::allocator allocator;
			const auto result = allocator.allocate<target::WeaponSFXPackage>();
			result->name = target::xhash_named(loaded->name);
			result->unknown50 = non_null_string(loaded->szAdsrBaseSetting);
			result->unknown58 = non_null_string(loaded->szWeapSndReflectionClass);
			result->unknown60 = non_null_string(loaded->szWeapSndReflFrontOverride);
			result->unknownA8 = non_null_string(loaded->szWeapSndReflDistantOverride);
			result->unknownB0 = "";

			if (loaded->sounds)
			{
				result->sounds = allocator.allocate<target::WeaponSFXPackageSounds>();
				static constexpr std::pair<unsigned int, unsigned int> sound_slots[] = {
					{0, 0}, {1, 1}, {2, 2},
					{11, 13}, {12, 14}, {15, 17}, {16, 18},
					{37, 50}, {38, 51},
					{61, 76}, {65, 80}, {68, 83}, {70, 85}, {72, 87},
				};
				for (const auto& [src_idx, dst_idx] : sound_slots)
				{
					const auto alias = loaded->sounds->sounds[src_idx].name;
					if (alias && *alias)
					{
						result->sounds->sounds[dst_idx] = sound::alias_hash(alias);
						sound::require_alias(alias);
					}
				}
			}

			const auto require_bank_aliases = [](const SndBankTransient* ref)
			{
				if (!ref || !ref->name)
				{
					return;
				}

				const auto loaded_bank = static_cast<const SndBankTransient*>(db_find_asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, ref->name));
				if (!loaded_bank || !loaded_bank->bank.alias)
				{
					return;
				}

				for (auto i = 0u; i < loaded_bank->bank.aliasCount; i++)
				{
					if (const auto alias = loaded_bank->bank.alias[i].aliasName; alias && *alias)
					{
						sound::require_alias(alias);
					}
				}
			};
			require_bank_aliases(loaded->detailSoundBankPlayer);
			require_bank_aliases(loaded->detailSoundBankNPC);

			for (auto i = 0u; weapon->notetrackSoundMapValues && i < weapon->numNotetrackSoundMappings; i++)
			{
				if (const auto alias = SL_ConvertToString(weapon->notetrackSoundMapValues[i]); alias && *alias)
				{
					sound::require_alias(alias);
				}
			}

			target::sfx_package::dump(result);
			add_csv_row("sfxpkg", loaded->name);
		}
	}

	target::WeaponCompleteDef* convert(const WeaponCompleteDef* asset, utils::memory::allocator& allocator)
	{
		const auto result = allocator.allocate<target::WeaponCompleteDef>();
		result->name = target::xhash_named(asset->szInternalName);
		result->szInternalName = asset->szInternalName;
		result->weapDef = convert_def(asset, asset->weapDef, allocator);
		result->szDisplayName = non_null_string(asset->szDisplayName);
		result->unknown48 = "";
		result->hideTags = allocator.allocate_array<unsigned int>(0x20);
		convert_attachment_slots(asset, result, allocator);

		if (asset->notetrackSoundMapKeys && asset->notetrackSoundMapValues)
		{
			result->numNotetrackSoundMappings = asset->numNotetrackSoundMappings;
			result->notetrackSoundMapKeys = copy_array(asset->notetrackSoundMapKeys, asset->numNotetrackSoundMappings, allocator);
			result->notetrackSoundMapValues = copy_array(asset->notetrackSoundMapValues, asset->numNotetrackSoundMappings, allocator);
		}

		result->killIconMat = material::reference(asset->killIconMat, allocator);
		result->dpadIconMat = material::reference(asset->dpadIconMat, allocator);
		result->dpadIconInactiveMat = material::reference(asset->dpadIconInactiveMat, allocator);
		result->killIconImg = image_reference(asset->killIconImg, allocator);
		result->dpadIconImg = image_reference(asset->dpadIconImg, allocator);
		result->dpadIconInactiveImg = image_reference(asset->dpadIconInactiveImg, allocator);
		result->zoomSettings = convert_zoom_settings(asset->zoomSettings);
		result->iAdsTransInTime = asset->iAdsTransInTime;
		result->iAdsTransOutTime = asset->iAdsTransOutTime;
		result->iAdsTransInToOutTime = asset->iAdsTransInToOutTime;
		result->iAdsTransOutToInTime = asset->iAdsTransOutToInTime;
		result->iAdsTransInTimeAlt = 300;
		result->iAdsTransOutTimeAlt = 600;
		result->iAdsTransInToOutTimeAlt = 150;
		result->iAdsTransOutToInTimeAlt = 200;
		result->iClipSize = asset->iClipSize;
		result->vfxImpactType = static_cast<target::ImpactType>(asset->vfxImpactType);
		result->impactType = asset->weapDef->weapType == WEAPTYPE_BULLET ? 2 : 0;
		result->penetrateMultiplier = asset->penetrateMultiplier;
		result->ammoDropStockMax = asset->ammoDropStockMax;
		result->useSceneDof = asset->useSceneDof;
		result->adsDofPhysicalFstop = asset->adsDofPhysicalFstop;
		result->adsDofPhysicalFocusDistance = asset->adsDofPhysicalFocusDistance;
		result->adsDofPhysicalFocalTag = asset->adsDofPhysicalFocalTag;
		result->adsDofPhysicalReloadFstop = asset->adsDofPhysicalReloadFstop;
		result->adsDofPhysicalReloadFocusDistance = asset->adsDofPhysicalReloadFocusDistance;
		result->szAltModeInactiveName = non_null_string(asset->szAltModeInactiveName);
		result->dynamicIconAnimationName = non_null_string(asset->dynamicIconAnimationName);
		result->szLUIWeaponInfoWidgetName = non_null_string(asset->szLUIWeaponInfoWidgetName);
		result->szLUIWeaponInfoWidgetTag = non_null_string(asset->szLUIWeaponInfoWidgetTag);
		result->szLUICrosshairWidget = non_null_string(asset->szLUICrosshairWidget);
		return result;
	}

	void dump(WeaponCompleteDef* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		for (auto i = 0u; i < std::size(converted->weapDef->accuracyGraphs); i++)
		{
			if (const auto accuracy = converted->weapDef->accuracyGraphs[i])
			{
				target::weapon_accuracy::dump(accuracy);
				add_csv_row("weaponaccuracy", asset->weapDef->accuracyGraphName[i]);
			}
		}

		if (const auto package = asset->weapDef->szXAnims; package && package->anims)
		{
			animpackage::dump(package);
		}

		convert_and_dump_vfx_package(asset->weapDef->vfxPackage);
		convert_and_dump_sfx_package(asset->weapDef->sfxPackage, asset);

		for (const auto& slot : converted->attachments)
		{
			for (auto i = 0u; i < slot.numAttachments; i++)
			{
				if (const auto attachment = slot.attachments[i])
				{
					target::weapon_attachment::dump(attachment);
					add_csv_row("attachment", attachment->szInternalName);
				}
			}
		}

		target::weapon::dump(converted);
		add_csv_row("weapon", asset->szInternalName);
	}
}
