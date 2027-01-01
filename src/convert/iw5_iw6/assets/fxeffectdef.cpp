#include <std_include.hpp>
#include "../include.hpp"
#include "comworld.hpp"
#include "fxeffectdef.hpp"

#include <iw6/assets/fxeffectdef.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace fxeffectdef
	{
		const char* get_effect_name(const char* name, utils::memory::allocator& mem)
		{
			const std::string_view view = name;
			return view.starts_with("fx/") || view.starts_with("vfx/") ? name : mem.duplicate_string("fx/"s + name); // Scr_LoadFX (0x1403B2F60)
		}

		namespace
		{
			zonetool::iw6::FxEffectDefRef effect_reference(const FxEffectDefRef& source, utils::memory::allocator& mem)
			{
				zonetool::iw6::FxEffectDefRef result{};
				if (source.name.get())
				{
					result.handle = mem.allocate<zonetool::iw6::FxEffectDef>();
					result.handle->name = get_effect_name(source.name.get(), mem);
				}

				return result;
			}

			zonetool::iw6::FxElemVisuals convert_visuals(const FxElemType type, const FxElemVisuals& visuals, utils::memory::allocator& mem)
			{
				zonetool::iw6::FxElemVisuals result{};
				switch (type)
				{
				case FX_ELEM_TYPE_MODEL:
					result.model = name_reference<zonetool::iw6::XModel>(visuals.model.get(), mem);
					break;
				case FX_ELEM_TYPE_OMNI_LIGHT:
				case FX_ELEM_TYPE_SPOT_LIGHT:
					result.lightDef = name_reference<zonetool::iw6::GfxLightDef>(visuals.lightDef.get(), mem);
					break;
				case FX_ELEM_TYPE_SOUND:
					result.soundName = visuals.soundName.get();
					break;
				case FX_ELEM_TYPE_RUNNER:
					result.effectDef = effect_reference(visuals.effectDef, mem);
					break;
				default:
					result.material = name_reference<zonetool::iw6::Material>(visuals.material.get(), mem);
					break;
				}

				return result;
			}
		}

		zonetool::iw6::FxElemType convert_elem_type(zonetool::iw5::FxElemType type)
		{
			switch (type)
			{
			case zonetool::iw5::FX_ELEM_TYPE_SPRITE_BILLBOARD:
				return zonetool::iw6::FX_ELEM_TYPE_SPRITE_BILLBOARD;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_SPRITE_ORIENTED:
				return zonetool::iw6::FX_ELEM_TYPE_SPRITE_ORIENTED;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_TAIL:
				return zonetool::iw6::FX_ELEM_TYPE_TAIL;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_TRAIL:
				return zonetool::iw6::FX_ELEM_TYPE_TRAIL;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_CLOUD:
				return zonetool::iw6::FX_ELEM_TYPE_CLOUD;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_SPARKCLOUD:
				return zonetool::iw6::FX_ELEM_TYPE_SPARK_CLOUD;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_SPARKFOUNTAIN:
				return zonetool::iw6::FX_ELEM_TYPE_SPARK_FOUNTAIN;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_MODEL:
				return zonetool::iw6::FX_ELEM_TYPE_MODEL;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_OMNI_LIGHT:
				return zonetool::iw6::FX_ELEM_TYPE_OMNI_LIGHT;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_SPOT_LIGHT:
				return zonetool::iw6::FX_ELEM_TYPE_SPOT_LIGHT;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_SOUND:
				return zonetool::iw6::FX_ELEM_TYPE_SOUND;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_DECAL:
				return zonetool::iw6::FX_ELEM_TYPE_DECAL;
				break;
			case zonetool::iw5::FX_ELEM_TYPE_RUNNER:
				return zonetool::iw6::FX_ELEM_TYPE_RUNNER;
				break;
			}

			return zonetool::iw6::FX_ELEM_TYPE_SPRITE_BILLBOARD;
		}

		unsigned int convert_elem_flags(unsigned int flags)
		{
			unsigned int IW6_flags = 0;
			auto convert = [&](unsigned int a, unsigned int b, unsigned int mask = 0)
			{
				IW6_flags |= ((flags & (mask ? mask : a)) == a) ? b : 0;
			};

			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_RELATIVE_TO_EFFECT, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_RELATIVE_TO_EFFECT);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_FRUSTUM_CULL, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_FRUSTUM_CULL);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUNNER_USES_RAND_ROT, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUNNER_USES_RAND_ROT);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_NONE, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_NONE, zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_SPHERE, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_SPHERE, zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_CYLINDER, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_CYLINDER, zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_OFFSET_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_WORLD, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_WORLD, zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_SPAWN, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_SPAWN, zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_EFFECT, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_EFFECT, zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_OFFSET, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_OFFSET, zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_MASK);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_CAMERA, zonetool::iw6::FxElemDefFlags::FX_ELEM_RUN_RELATIVE_TO_CAMERA);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_DIE_ON_TOUCH, zonetool::iw6::FxElemDefFlags::FX_ELEM_DIE_ON_TOUCH);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_DRAW_PAST_FOG, zonetool::iw6::FxElemDefFlags::FX_ELEM_DRAW_PAST_FOG);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_DRAW_WITH_VIEWMODEL, zonetool::iw6::FxElemDefFlags::FX_ELEM_DRAW_WITH_VIEWMODEL);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_BLOCK_SIGHT, zonetool::iw6::FxElemDefFlags::FX_ELEM_BLOCK_SIGHT);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_DRAW_IN_THERMAL_VIEW_ONLY, zonetool::iw6::FxElemDefFlags::FX_ELEM_DRAW_IN_THERMAL_VIEW_ONLY);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_TRAIL_ORIENT_BY_VELOCITY, zonetool::iw6::FxElemDefFlags::FX_ELEM_TRAIL_ORIENT_BY_VELOCITY);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_EMIT_BOLT, zonetool::iw6::FxElemDefFlags::FX_ELEM_EMIT_BOLT);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_EMIT_ORIENT_BY_ELEM, zonetool::iw6::FxElemDefFlags::FX_ELEM_EMIT_ORIENT_BY_ELEM);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_USE_OCCLUSION_QUERY, zonetool::iw6::FxElemDefFlags::FX_ELEM_USE_OCCLUSION_QUERY);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_NODRAW_IN_THERMAL_VIEW, zonetool::iw6::FxElemDefFlags::FX_ELEM_NODRAW_IN_THERMAL_VIEW, zonetool::iw5::FxElemDefFlags::FX_ELEM_THERMAL_MASK);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_SPAWN_IMPACT_FX_WITH_SURFACE_NAME, zonetool::iw6::FxElemDefFlags::FX_ELEM_SPAWN_IMPACT_FX_WITH_SURFACE_NAME);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_RECEIVE_DYNAMIC_LIGHT, zonetool::iw6::FxElemDefFlags::FX_ELEM_RECEIVE_DYNAMIC_LIGHT);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_VOLUMETRIC_TRAIL, zonetool::iw6::FxElemDefFlags::FX_ELEM_VOLUMETRIC_TRAIL);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_USE_COLLISION, zonetool::iw6::FxElemDefFlags::FX_ELEM_USE_COLLISION);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_USE_VECTORFIELDS, zonetool::iw6::FxElemDefFlags::FX_ELEM_USE_VECTORFIELDS);
			//convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_NO_SURFACE_HDR_SCALAR, zonetool::iw6::FxElemDefFlags::FX_ELEM_NO_SURFACE_HDR_SCALAR);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_HAS_VELOCITY_GRAPH_LOCAL, zonetool::iw6::FxElemDefFlags::FX_ELEM_HAS_VELOCITY_GRAPH_LOCAL);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_HAS_VELOCITY_GRAPH_WORLD, zonetool::iw6::FxElemDefFlags::FX_ELEM_HAS_VELOCITY_GRAPH_WORLD);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_HAS_GRAVITY, zonetool::iw6::FxElemDefFlags::FX_ELEM_HAS_GRAVITY);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_USE_MODEL_PHYSICS, zonetool::iw6::FxElemDefFlags::FX_ELEM_USE_MODEL_PHYSICS);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_NONUNIFORM_SCALE, zonetool::iw6::FxElemDefFlags::FX_ELEM_NONUNIFORM_SCALE);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_CUBE, zonetool::iw6::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_CUBE, zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_LARGE, zonetool::iw6::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_LARGE, zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_MEDIUM, zonetool::iw6::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_MEDIUM, zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_SMALL, zonetool::iw6::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_SPHERE_SMALL, zonetool::iw5::FxElemDefFlags::FX_ELEM_CLOUD_SHAPE_MASK);
			convert(zonetool::iw5::FxElemDefFlags::FX_ELEM_FOUNTAIN_DISABLE_COLLISION, zonetool::iw6::FxElemDefFlags::FX_ELEM_FOUNTAIN_DISABLE_COLLISION);

			return IW6_flags;
		}

		void GenerateIW6FxElemDef(zonetool::iw6::FxElemDef* iw6_elem, FxElemDef* elem, utils::memory::allocator& mem)
		{
			iw6_elem->flags = static_cast<zonetool::iw6::FxElemDefFlags>(convert_elem_flags(elem->flags));
			iw6_elem->flags2 = 0;
			memcpy(&iw6_elem->spawn, &elem->spawn, sizeof(FxSpawnDef));
			memcpy(&iw6_elem->spawnRange, &elem->spawnRange, sizeof(FxFloatRange));
			memcpy(&iw6_elem->fadeInRange, &elem->fadeInRange, sizeof(FxFloatRange));
			memcpy(&iw6_elem->fadeOutRange, &elem->fadeOutRange, sizeof(FxFloatRange));
			iw6_elem->spawnFrustumCullRadius = elem->spawnFrustumCullRadius;
			memcpy(&iw6_elem->spawnDelayMsec, &elem->spawnDelayMsec, sizeof(FxIntRange));
			memcpy(&iw6_elem->lifeSpanMsec, &elem->lifeSpanMsec, sizeof(FxIntRange));
			memcpy(&iw6_elem->spawnOrigin, &elem->spawnOrigin, sizeof(FxFloatRange[3]));
			memcpy(&iw6_elem->spawnOffsetRadius, &elem->spawnOffsetRadius, sizeof(FxFloatRange));
			memcpy(&iw6_elem->spawnOffsetHeight, &elem->spawnOffsetHeight, sizeof(FxFloatRange));
			memcpy(&iw6_elem->spawnAngles, &elem->spawnAngles, sizeof(FxFloatRange[3]));
			memcpy(&iw6_elem->angularVelocity, &elem->angularVelocity, sizeof(FxFloatRange[3]));
			memcpy(&iw6_elem->initialRotation, &elem->initialRotation, sizeof(FxFloatRange));
			memcpy(&iw6_elem->gravity, &elem->gravity, sizeof(FxFloatRange));
			memcpy(&iw6_elem->reflectionFactor, &elem->reflectionFactor, sizeof(FxFloatRange));
			memcpy(&iw6_elem->atlas, &elem->atlas, sizeof(FxElemAtlas));
			iw6_elem->elemType = convert_elem_type(elem->elemType);
			iw6_elem->elemLitType = elem->lightingFrac ? zonetool::iw6::FX_ELEM_LIT_TYPE_LIGHTGRID_SPAWN_SINGLE : zonetool::iw6::FX_ELEM_LIT_TYPE_NONE;
			iw6_elem->visualCount = elem->visualCount;
			iw6_elem->velIntervalCount = elem->velIntervalCount;
			iw6_elem->visStateIntervalCount = elem->visStateIntervalCount;

			REINTERPRET_CAST_SAFE_TO_FROM(iw6_elem->velSamples, elem->velSamples);

			if (elem->visSamples)
			{
				iw6_elem->visSamples = mem.allocate_array<zonetool::iw6::FxElemVisStateSample>(elem->visStateIntervalCount + 1);
				for (int i = 0; i < elem->visStateIntervalCount + 1; i++)
				{
					// base
					iw6_elem->visSamples[i].base.color[0] = static_cast<int>(elem->visSamples[i].base.color[2]) / 255.0f;
					iw6_elem->visSamples[i].base.color[1] = static_cast<int>(elem->visSamples[i].base.color[1]) / 255.0f;
					iw6_elem->visSamples[i].base.color[2] = static_cast<int>(elem->visSamples[i].base.color[0]) / 255.0f;
					iw6_elem->visSamples[i].base.color[3] = static_cast<int>(elem->visSamples[i].base.color[3]) / 255.0f;
					iw6_elem->visSamples[i].base.unlitHDRScale = 1.0f;
					iw6_elem->visSamples[i].base.rotationDelta = elem->visSamples[i].base.rotationDelta;
					iw6_elem->visSamples[i].base.rotationTotal = elem->visSamples[i].base.rotationTotal;
					memcpy(&iw6_elem->visSamples[i].base.size, &elem->visSamples[i].base.size, sizeof(float[2]));
					iw6_elem->visSamples[i].base.scale = elem->visSamples[i].base.scale;

					// amplitude
					iw6_elem->visSamples[i].amplitude.color[0] = static_cast<int>(elem->visSamples[i].amplitude.color[2]) / 255.0f;
					iw6_elem->visSamples[i].amplitude.color[1] = static_cast<int>(elem->visSamples[i].amplitude.color[1]) / 255.0f;
					iw6_elem->visSamples[i].amplitude.color[2] = static_cast<int>(elem->visSamples[i].amplitude.color[0]) / 255.0f;
					iw6_elem->visSamples[i].amplitude.color[3] = static_cast<int>(elem->visSamples[i].amplitude.color[3]) / 255.0f;
					iw6_elem->visSamples[i].amplitude.unlitHDRScale = 1.0f;
					iw6_elem->visSamples[i].amplitude.rotationDelta = elem->visSamples[i].amplitude.rotationDelta;
					iw6_elem->visSamples[i].amplitude.rotationTotal = elem->visSamples[i].amplitude.rotationTotal;
					memcpy(&iw6_elem->visSamples[i].amplitude.size, &elem->visSamples[i].amplitude.size, sizeof(float[2]));
					iw6_elem->visSamples[i].amplitude.scale = elem->visSamples[i].amplitude.scale;

					if (elem->elemType == FX_ELEM_TYPE_OMNI_LIGHT || elem->elemType == FX_ELEM_TYPE_SPOT_LIGHT)
					{
						const auto average_scale = elem->visSamples[i].base.scale + elem->visSamples[i].amplitude.scale / 2.0f;
						comworld::convert_light_color(iw6_elem->visSamples[i].base.color, average_scale);
						comworld::convert_light_color(iw6_elem->visSamples[i].amplitude.color, average_scale);
					}
				}
			}

			if (elem->elemType == FX_ELEM_TYPE_DECAL)
			{
				iw6_elem->visuals.markArray = mem.allocate_array<zonetool::iw6::FxElemMarkVisuals>(elem->visualCount);
				for (int i = 0; i < elem->visualCount; i++)
				{
					iw6_elem->visuals.markArray[i].materials[0] = name_reference<zonetool::iw6::Material>(native(elem->visuals.markArray[i].materials[0]), mem); // mc
					iw6_elem->visuals.markArray[i].materials[1] = name_reference<zonetool::iw6::Material>(native(elem->visuals.markArray[i].materials[1]), mem); // wc
					iw6_elem->visuals.markArray[i].materials[2] = name_reference<zonetool::iw6::Material>(native(elem->visuals.markArray[i].materials[1]), mem); // wc displacement
				}
			}
			else if (elem->visualCount > 1)
			{
				iw6_elem->visuals.array = mem.allocate_array<zonetool::iw6::FxElemVisuals>(elem->visualCount);
				for (int i = 0; i < elem->visualCount; i++)
				{
					iw6_elem->visuals.array[i] = convert_visuals(elem->elemType, elem->visuals.array[i], mem);
				}
			}
			else if (elem->visualCount)
			{
				iw6_elem->visuals.instance = convert_visuals(elem->elemType, elem->visuals.instance, mem);
			}

			memcpy(&iw6_elem->collBounds, &elem->collBounds, sizeof(float[3][2]));

			iw6_elem->effectOnImpact = effect_reference(elem->effectOnImpact, mem);
			iw6_elem->effectOnDeath = effect_reference(elem->effectOnDeath, mem);
			iw6_elem->effectEmitted = effect_reference(elem->effectEmitted, mem);
			memcpy(&iw6_elem->emitDist, &elem->emitDist, sizeof(FxFloatRange));
			memcpy(&iw6_elem->emitDistVariance, &elem->emitDistVariance, sizeof(FxFloatRange));

			switch (elem->elemType)
			{
			case FX_ELEM_TYPE_TRAIL:
				iw6_elem->extended.trailDef = mem.allocate<zonetool::iw6::FxTrailDef>();
				iw6_elem->extended.trailDef->scrollTimeMsec = elem->extended.trailDef->scrollTimeMsec;
				iw6_elem->extended.trailDef->repeatDist = elem->extended.trailDef->repeatDist;
				iw6_elem->extended.trailDef->invSplitDist = elem->extended.trailDef->invSplitDist;
				iw6_elem->extended.trailDef->invSplitArcDist = elem->extended.trailDef->invSplitArcDist;
				iw6_elem->extended.trailDef->invSplitTime = elem->extended.trailDef->invSplitTime;

				iw6_elem->extended.trailDef->vertCount = elem->extended.trailDef->vertCount;
				iw6_elem->extended.trailDef->verts = mem.allocate_array<zonetool::iw6::FxTrailVertex>(iw6_elem->extended.trailDef->vertCount);
				for (int i = 0; i < iw6_elem->extended.trailDef->vertCount; i++)
				{
					memcpy(&iw6_elem->extended.trailDef->verts[i].pos, &elem->extended.trailDef->verts[i].pos, sizeof(float[2]));
					memcpy(&iw6_elem->extended.trailDef->verts[i].normal, &elem->extended.trailDef->verts[i].normal, sizeof(float[2]));
					memcpy(&iw6_elem->extended.trailDef->verts[i].texCoord, &elem->extended.trailDef->verts[i].texCoord, sizeof(float[2]));
				}

				iw6_elem->extended.trailDef->indCount = elem->extended.trailDef->indCount;
				REINTERPRET_CAST_SAFE_TO_FROM(iw6_elem->extended.trailDef->inds, elem->extended.trailDef->inds);
				break;
			case FX_ELEM_TYPE_SPARKFOUNTAIN:
				REINTERPRET_CAST_SAFE_TO_FROM(iw6_elem->extended.sparkFountainDef, elem->extended.sparkFountainDef);
				break;
			case FX_ELEM_TYPE_SPOT_LIGHT:
				iw6_elem->extended.spotLightDef = mem.allocate<zonetool::iw6::FxSpotLightDef>();
				if (elem->extended.spotLightDef)
				{
					iw6_elem->extended.spotLightDef->fovInnerFraction = elem->extended.spotLightDef->fovInnerFraction;
					iw6_elem->extended.spotLightDef->startRadius = elem->extended.spotLightDef->startRadius;
					iw6_elem->extended.spotLightDef->endRadius = elem->extended.spotLightDef->endRadius;
					iw6_elem->extended.spotLightDef->brightness = elem->extended.spotLightDef->brightness;
					iw6_elem->extended.spotLightDef->maxLength = elem->extended.spotLightDef->maxLength;
					iw6_elem->extended.spotLightDef->exponent = elem->extended.spotLightDef->exponent;
				}
				break;
			default:
				iw6_elem->extended.unknownDef = elem->extended.unknownDef;
				break;
			}

			// check:
			iw6_elem->sortOrder = elem->sortOrder;
			iw6_elem->lightingFrac = elem->lightingFrac;
			iw6_elem->useItemClip = elem->useItemClip;
			iw6_elem->fadeInfo = elem->fadeInfo;
			iw6_elem->randomSeed = elem->randomSeed;
			iw6_elem->litMaxColorChangePerSec = 0.0f;
			iw6_elem->unlitHDRScalar = 1.0f;
			iw6_elem->litHDRScalar = 1.0f;
			iw6_elem->litUnlitBlendFactor = static_cast<float>(elem->lightingFrac) / 255.0f;
		}

		zonetool::iw6::FxEffectDef* GenerateIW6FxEffectDef(FxEffectDef* asset, utils::memory::allocator& mem)
		{
			auto* iw6_asset = mem.allocate<zonetool::iw6::FxEffectDef>();
			iw6_asset->name = get_effect_name(asset->name.get(), mem);

			iw6_asset->flags = asset->flags; // convert? should be the same...
			iw6_asset->totalSize = asset->totalSize;
			iw6_asset->msecLoopingLife = asset->msecLoopingLife;
			iw6_asset->elemDefCountLooping = asset->elemDefCountLooping;
			iw6_asset->elemDefCountOneShot = asset->elemDefCountOneShot;
			iw6_asset->elemDefCountEmission = asset->elemDefCountEmission;
			iw6_asset->elemMaxRadius = 0;
			iw6_asset->occlusionQueryDepthBias = asset->occlusionQueryDepthBias;
			iw6_asset->occlusionQueryFadeIn = asset->occlusionQueryFadeIn;
			iw6_asset->occlusionQueryFadeOut = asset->occlusionQueryFadeOut;
			iw6_asset->occlusionQueryScaleRange.base = asset->occlusionQueryScaleRange.base;
			iw6_asset->occlusionQueryScaleRange.amplitude = asset->occlusionQueryScaleRange.amplitude;

			iw6_asset->elemDefs = mem.allocate_array<zonetool::iw6::FxElemDef>(asset->elemDefCountLooping + asset->elemDefCountOneShot + asset->elemDefCountEmission);
			for (auto i = 0; i < asset->elemDefCountLooping + asset->elemDefCountOneShot + asset->elemDefCountEmission; i++)
			{
				GenerateIW6FxElemDef(&iw6_asset->elemDefs[i], &asset->elemDefs[i], mem);
				iw6_asset->elemMaxRadius = std::max(iw6_asset->elemMaxRadius, iw6_asset->elemDefs[i].spawnFrustumCullRadius);
			}

			return iw6_asset;
		}

		zonetool::iw6::FxEffectDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 fx
			return GenerateIW6FxEffectDef(asset, allocator);
		}

		void dump(FxEffectDef* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::fx_effect_def::dump(converted_asset);
		}
	}
}
