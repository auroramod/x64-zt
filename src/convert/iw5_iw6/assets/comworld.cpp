#include <std_include.hpp>
#include "../include.hpp"
#include "comworld.hpp"

#include <iw6/assets/comworld.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace comworld
	{
		namespace
		{
			float srgb_to_linear(const float value)
			{
				return value <= 0.03928f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
			}
		}

		void convert_light_color(float* color, const float intensity)
		{
			if (current_source_game() == source_game::iw3 || intensity <= 0.0f)
			{
				return;
			}

			for (auto i = 0; i < 3; i++)
			{
				color[i] = srgb_to_linear(color[i] * intensity) / intensity; // iw5 0x663690
			}
		}

		zonetool::iw6::ComWorld* GenerateIW6ComWorld(ComWorld* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 ComWorld structure
			const auto iw6_asset = mem.allocate<zonetool::iw6::ComWorld>();

			iw6_asset->name = asset->name.get();
			iw6_asset->isInUse = asset->isInUse;
			iw6_asset->primaryLightCount = asset->primaryLightCount;
			iw6_asset->primaryLights = mem.allocate_array<zonetool::iw6::ComPrimaryLight>(iw6_asset->primaryLightCount);
			for (unsigned int i = 0; i < iw6_asset->primaryLightCount; i++)
			{
				iw6_asset->primaryLights[i].type = asset->primaryLights[i].type; // don't think there is a need for converting
				iw6_asset->primaryLights[i].canUseShadowMap = asset->primaryLights[i].canUseShadowMap;
				iw6_asset->primaryLights[i].exponent = asset->primaryLights[i].exponent;
				iw6_asset->primaryLights[i].unused = asset->primaryLights[i].unused;
				memcpy(&iw6_asset->primaryLights[i].color, &asset->primaryLights[i].color, sizeof(float[3]));
				convert_light_color(iw6_asset->primaryLights[i].color);
				memcpy(&iw6_asset->primaryLights[i].dir, &asset->primaryLights[i].dir, sizeof(float[3]));
				memcpy(&iw6_asset->primaryLights[i].up, &asset->primaryLights[i].up, sizeof(float[3]));
				memcpy(&iw6_asset->primaryLights[i].origin, &asset->primaryLights[i].origin, sizeof(float[3]));
				iw6_asset->primaryLights[i].radius = asset->primaryLights[i].radius;
				iw6_asset->primaryLights[i].cosHalfFovOuter = asset->primaryLights[i].cosHalfFovOuter;
				iw6_asset->primaryLights[i].cosHalfFovInner = asset->primaryLights[i].cosHalfFovInner;
				iw6_asset->primaryLights[i].cosHalfFovExpanded = asset->primaryLights[i].cosHalfFovExpanded;
				iw6_asset->primaryLights[i].rotationLimit = asset->primaryLights[i].rotationLimit;
				iw6_asset->primaryLights[i].translationLimit = asset->primaryLights[i].translationLimit;
				iw6_asset->primaryLights[i].cucRotationOffsetRad = 0;
				iw6_asset->primaryLights[i].cucRotationSpeedRad = 0;
				memset(&iw6_asset->primaryLights[i].cucScrollVector, 0, sizeof(float[2]));
				memset(&iw6_asset->primaryLights[i].cucScaleVector, 0, sizeof(float[2]));
				memset(&iw6_asset->primaryLights[i].cucTransVector, 0, sizeof(float[2]));
				iw6_asset->primaryLights[i].defName = asset->primaryLights[i].defName;

				if (iw6_asset->primaryLights[i].type == 2)
				{
					iw6_asset->primaryLights[i].cucScaleVector[0] = 1.0f;
					iw6_asset->primaryLights[i].cucScaleVector[1] = 1.0f;
				}
				else if (iw6_asset->primaryLights[i].type == 3)
				{
					iw6_asset->primaryLights[i].cucScaleVector[0] = 1.0f;
					iw6_asset->primaryLights[i].cucScaleVector[1] = 1.0f;
				}
			}

			iw6_asset->primaryLightEnvCount = iw6_asset->primaryLightCount + 1;
			iw6_asset->primaryLightEnvs = mem.allocate_array<zonetool::iw6::ComPrimaryLightEnv>(iw6_asset->primaryLightEnvCount);
			
			for (unsigned int i = 1; i < iw6_asset->primaryLightCount; i++)
			{
				iw6_asset->primaryLightEnvs[i].numIndices = 1;
				iw6_asset->primaryLightEnvs[i].primaryLightIndices[0] = static_cast<unsigned short>(i);
			}

			iw6_asset->primaryLightEnvs[iw6_asset->primaryLightEnvCount - 1].numIndices = 1;
			iw6_asset->primaryLightEnvs[iw6_asset->primaryLightEnvCount - 1].primaryLightIndices[0] = 2047;

			return iw6_asset;
		}

		zonetool::iw6::ComWorld* convert(ComWorld* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 comworld
			return GenerateIW6ComWorld(asset, allocator);
		}

		void dump(ComWorld* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::com_world::dump(converted_asset);
		}
	}
}
