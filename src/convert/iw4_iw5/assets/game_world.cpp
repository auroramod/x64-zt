#include <std_include.hpp>

#include "../include.hpp"
#include "game_world.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace game_world
	{
		zonetool::iw5::GlassWorld* convert(zonetool::iw4::GameWorldMp* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::GlassWorld>();
			COPY_POINTER_RAW(name);

			const auto data = asset->g_glassData.get();
			if (!data)
			{
				return new_asset;
			}

			const auto new_data = allocator.allocate<zonetool::iw5::G_GlassData>();
			new_data->pieceCount = data->pieceCount;
			new_data->damageToWeaken = data->damageToWeaken;
			new_data->damageToDestroy = data->damageToDestroy;
			new_data->glassNameCount = data->glassNameCount;

			const auto pieces = allocator.allocate<zonetool::iw5::G_GlassPiece>(data->pieceCount);
			for (auto i = 0u; i < data->pieceCount; i++)
			{
				const auto& piece = data->glassPieces.get()[i];
				pieces[i].damageTaken = piece.damageTaken;
				pieces[i].collapseTime = piece.collapseTime;
				pieces[i].lastStateChangeTime = piece.lastStateChangeTime;
				pieces[i].impactDir = piece.impactDir;
				std::memcpy(pieces[i].impactPos, piece.impactPos, sizeof(piece.impactPos));
			}
			new_data->glassPieces = pieces;

			const auto names = allocator.allocate<zonetool::iw5::G_GlassName>(data->glassNameCount);
			for (auto i = 0u; i < data->glassNameCount; i++)
			{
				const auto& name = data->glassNames.get()[i];
				names[i].nameStr.value = name.nameStr.value;
				names[i].name = name.name;
				names[i].pieceCount = name.pieceCount;

				if (name.pieceIndices)
				{
					const auto indices = allocator.allocate<unsigned short>(name.pieceCount);
					std::memcpy(indices, name.pieceIndices.get(), sizeof(unsigned short) * name.pieceCount);
					names[i].pieceIndices = indices;
				}
			}
			new_data->glassNames = names;

			new_asset->g_glassData = new_data;
			return new_asset;
		}
	}
}
