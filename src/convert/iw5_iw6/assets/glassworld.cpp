#include <std_include.hpp>
#include "../include.hpp"
#include "glassworld.hpp"

#include <iw6/assets/glassworld.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace glassworld
	{
		zonetool::iw6::GlassWorld* GenerateIW6GlassWorld(GlassWorld* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 GlassWorld structure
			const auto iw6_asset = mem.allocate<zonetool::iw6::GlassWorld>();

			iw6_asset->name = asset->name.get();
			iw6_asset->g_glassData = mem.allocate<zonetool::iw6::G_GlassData>();
			iw6_asset->g_glassData->pieceCount = asset->g_glassData->pieceCount;
			iw6_asset->g_glassData->glassPieces = mem.allocate_array<zonetool::iw6::G_GlassPiece>(iw6_asset->g_glassData->pieceCount);
			for (unsigned int i = 0; i < iw6_asset->g_glassData->pieceCount; i++)
			{
				iw6_asset->g_glassData->glassPieces[i].damageTaken = asset->g_glassData->glassPieces[i].damageTaken;
				iw6_asset->g_glassData->glassPieces[i].collapseTime = asset->g_glassData->glassPieces[i].collapseTime;
				iw6_asset->g_glassData->glassPieces[i].lastStateChangeTime = asset->g_glassData->glassPieces[i].lastStateChangeTime;
				iw6_asset->g_glassData->glassPieces[i].impactDir = asset->g_glassData->glassPieces[i].impactDir;
				iw6_asset->g_glassData->glassPieces[i].impactPos[0] = asset->g_glassData->glassPieces[i].impactPos[0];
				iw6_asset->g_glassData->glassPieces[i].impactPos[1] = asset->g_glassData->glassPieces[i].impactPos[1];
			}
			iw6_asset->g_glassData->damageToWeaken = asset->g_glassData->damageToWeaken;
			iw6_asset->g_glassData->damageToDestroy = asset->g_glassData->damageToDestroy;
			iw6_asset->g_glassData->glassNameCount = asset->g_glassData->glassNameCount;
			iw6_asset->g_glassData->glassNames = mem.allocate_array<zonetool::iw6::G_GlassName>(iw6_asset->g_glassData->glassNameCount);
			for (unsigned int i = 0; i < iw6_asset->g_glassData->glassNameCount; i++)
			{
				iw6_asset->g_glassData->glassNames[i].nameStr = asset->g_glassData->glassNames[i].nameStr;
				iw6_asset->g_glassData->glassNames[i].name = static_cast<zonetool::iw6::scr_string_t>(asset->g_glassData->glassNames[i].name);
				iw6_asset->g_glassData->glassNames[i].pieceCount = asset->g_glassData->glassNames[i].pieceCount;
				iw6_asset->g_glassData->glassNames[i].pieceIndices = reinterpret_cast<unsigned __int16*>(native(asset->g_glassData->glassNames[i].pieceIndices));
			}
			memcpy(&iw6_asset->g_glassData->pad, asset->g_glassData->pad, sizeof(asset->g_glassData->pad));

			return iw6_asset;
		}

		zonetool::iw6::GlassWorld* convert(GlassWorld* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 glassworld
			return GenerateIW6GlassWorld(asset, allocator);
		}

		void dump(GlassWorld* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::glass_world::dump(converted_asset);
		}
	}
}
