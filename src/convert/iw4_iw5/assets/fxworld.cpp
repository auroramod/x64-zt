#include <std_include.hpp>

#include "../include.hpp"
#include "fxworld.hpp"
#include "physpreset.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace fxworld
	{
		namespace
		{
			zonetool::iw5::Material* material_reference(const x86::pointer<zonetool::iw4::Material>& material, x86::allocator& allocator)
			{
				if (!material)
				{
					return nullptr;
				}

				const auto reference = allocator.allocate<zonetool::iw5::Material>();
				reference->name.value = material->name.value;
				return reference;
			}

			void convert_defs(const zonetool::iw4::FxGlassSystem& source, zonetool::iw5::FxGlassSystem& target, x86::allocator& allocator)
			{
				target.defs = allocator.allocate<zonetool::iw5::FxGlassDef>(source.defCount);
				for (auto i = 0u; i < source.defCount; i++)
				{
					const auto& def = source.defs.get()[i];
					auto& new_def = target.defs.get()[i];

					new_def.halfThickness = def.halfThickness;
					std::memcpy(new_def.texVecs, def.texVecs, sizeof(def.texVecs));
					std::memcpy(new_def.color.array, def.color.array, sizeof(def.color.array));
					new_def.material = material_reference(def.material, allocator);
					new_def.materialShattered = material_reference(def.materialShattered, allocator);
					new_def.physPreset = def.physPreset ? physpreset::convert(def.physPreset.get(), allocator) : nullptr;
				}
			}

			void convert_piece_states(const zonetool::iw4::FxGlassSystem& source, zonetool::iw5::FxGlassSystem& target, x86::allocator& allocator)
			{
				if (!source.pieceStates)
				{
					return;
				}

				target.pieceStates = allocator.allocate<zonetool::iw5::FxGlassPieceState>(source.pieceLimit);
				for (auto i = 0u; i < source.pieceLimit; i++)
				{
					const auto& state = source.pieceStates.get()[i];
					auto& new_state = target.pieceStates.get()[i];

					std::memcpy(new_state.texCoordOrigin, state.texCoordOrigin, sizeof(state.texCoordOrigin));
					new_state.supportMask = state.supportMask;
					new_state.initIndex = state.initIndex;
					new_state.geoDataStart = state.geoDataStart;
					new_state.defIndex = state.defIndex;
					new_state.vertCount = state.vertCount;
					new_state.holeDataCount = state.holeDataCount;
					new_state.crackDataCount = state.crackDataCount;
					new_state.fanDataCount = state.fanDataCount;
					new_state.flags = state.flags;
					new_state.areaX2 = state.areaX2;
				}
			}
		}

		zonetool::iw5::FxWorld* convert(zonetool::iw4::FxWorld* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::FxWorld>();

			COPY_POINTER_RAW(name);
			COPY_VALUE(glassSys.time);
			COPY_VALUE(glassSys.prevTime);
			COPY_VALUE(glassSys.defCount);
			COPY_VALUE(glassSys.pieceLimit);
			COPY_VALUE(glassSys.pieceWordCount);
			COPY_VALUE(glassSys.initPieceCount);
			COPY_VALUE(glassSys.cellCount);
			COPY_VALUE(glassSys.activePieceCount);
			COPY_VALUE(glassSys.firstFreePiece);
			COPY_VALUE(glassSys.geoDataLimit);
			COPY_VALUE(glassSys.geoDataCount);
			COPY_VALUE(glassSys.initGeoDataCount);
			convert_defs(asset->glassSys, new_asset->glassSys, allocator);
			COPY_POINTER(glassSys.piecePlaces);
			convert_piece_states(asset->glassSys, new_asset->glassSys, allocator);
			COPY_POINTER(glassSys.pieceDynamics);
			COPY_POINTER(glassSys.geoData);
			COPY_POINTER(glassSys.isInUse);
			COPY_POINTER(glassSys.cellBits);
			COPY_POINTER_RAW(glassSys.visData);
			COPY_POINTER_RAW(glassSys.linkOrg);
			COPY_POINTER(glassSys.halfThickness);
			COPY_POINTER_RAW(glassSys.lightingHandles);
			COPY_POINTER(glassSys.initPieceStates);
			COPY_POINTER(glassSys.initGeoData);
			COPY_VALUE(glassSys.needToCompactData);
			COPY_VALUE(glassSys.initCount);
			COPY_VALUE(glassSys.effectChanceAccum);
			COPY_VALUE(glassSys.lastPieceDeletionTime);

			return new_asset;
		}
	}
}
