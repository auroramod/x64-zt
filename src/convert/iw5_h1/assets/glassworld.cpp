#include <std_include.hpp>
#include "../include.hpp"
#include "glassworld.hpp"

#include <h1/assets/glassworld.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace glassworld
	{
		zonetool::h1::GlassWorld* GenerateH1GlassWorld(GlassWorld* asset, utils::memory::allocator& mem)
		{
			// allocate H1 GlassWorld structure
			const auto h1_asset = mem.allocate<zonetool::h1::GlassWorld>();

			h1_asset->name = asset->name.get();
			h1_asset->g_glassData = mem.allocate<zonetool::h1::G_GlassData>();
			h1_asset->g_glassData->pieceCount = asset->g_glassData->pieceCount;
			h1_asset->g_glassData->glassPieces = mem.allocate_array<zonetool::h1::G_GlassPiece>(h1_asset->g_glassData->pieceCount);
			for (unsigned int i = 0; i < h1_asset->g_glassData->pieceCount; i++)
			{
				h1_asset->g_glassData->glassPieces[i].damageTaken = asset->g_glassData->glassPieces[i].damageTaken;
				h1_asset->g_glassData->glassPieces[i].collapseTime = asset->g_glassData->glassPieces[i].collapseTime;
				h1_asset->g_glassData->glassPieces[i].lastStateChangeTime = asset->g_glassData->glassPieces[i].lastStateChangeTime;
				h1_asset->g_glassData->glassPieces[i].impactDir = asset->g_glassData->glassPieces[i].impactDir;
				h1_asset->g_glassData->glassPieces[i].impactPos[0] = asset->g_glassData->glassPieces[i].impactPos[0];
				h1_asset->g_glassData->glassPieces[i].impactPos[1] = asset->g_glassData->glassPieces[i].impactPos[1];
			}
			h1_asset->g_glassData->damageToWeaken = asset->g_glassData->damageToWeaken;
			h1_asset->g_glassData->damageToDestroy = asset->g_glassData->damageToDestroy;
			h1_asset->g_glassData->glassNameCount = asset->g_glassData->glassNameCount;
			h1_asset->g_glassData->glassNames = mem.allocate_array<zonetool::h1::G_GlassName>(h1_asset->g_glassData->glassNameCount);
			for (unsigned int i = 0; i < h1_asset->g_glassData->glassNameCount; i++)
			{
				h1_asset->g_glassData->glassNames[i].nameStr = asset->g_glassData->glassNames[i].nameStr;
				h1_asset->g_glassData->glassNames[i].name = static_cast<zonetool::h1::scr_string_t>(asset->g_glassData->glassNames[i].name);
				h1_asset->g_glassData->glassNames[i].pieceCount = asset->g_glassData->glassNames[i].pieceCount;
				h1_asset->g_glassData->glassNames[i].pieceIndices = reinterpret_cast<unsigned __int16*>(native(asset->g_glassData->glassNames[i].pieceIndices));
			}
			memcpy(&h1_asset->g_glassData->pad, asset->g_glassData->pad, sizeof(asset->g_glassData->pad));

			return h1_asset;
		}

		zonetool::h1::GlassWorld* convert(GlassWorld* asset, utils::memory::allocator& allocator)
		{
			// generate h1 glassworld
			return GenerateH1GlassWorld(asset, allocator);
		}

		void dump(GlassWorld* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::glass_world::dump(converted_asset);
		}
	}
}
