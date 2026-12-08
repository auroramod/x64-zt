#include <std_include.hpp>
#include "fx_world.hpp"

#include <iw7/assets/fxworld.hpp>

namespace zonetool::iw5::converter::iw7
{
	namespace fx_world
	{
		namespace
		{
			namespace target = zonetool::iw7;

			constexpr auto glass_physics_asset = "glasschunkdummydefault";
			constexpr auto piece_break_effect = "vfx/code/glass/glass_shatter_piece";
			constexpr auto shatter_effect = "vfx/code/glass/glass_shatter_64x64";
			constexpr auto shatter_small_effect = "vfx/code/glass/glass_shatter_32x32";
			constexpr auto damaged_sound = "glass_pane_shatter";
			constexpr auto destroyed_sound = "glass_pane_blowout";
			constexpr auto destroyed_quiet_sound = "glass_pane_breakout";
			constexpr auto high_mip_radius_per_texel = 52.189148f;
			constexpr auto shattered_high_mip_radius_inv_sq = 1.0f;

			target::Material* material_reference(const x86::pointer<Material>& material, utils::memory::allocator& allocator)
			{
				if (!material.value)
				{
					return nullptr;
				}

				const auto reference = allocator.allocate<target::Material>();
				reference->name = allocator.duplicate_string(material->info.name.get());
				return reference;
			}

			target::FxCombinedDef vfx_reference(const char* name, utils::memory::allocator& allocator)
			{
				target::FxCombinedDef effect{};
				effect.type = target::FX_COMBINED_VFX;
				effect.u.vfx = allocator.allocate<target::ParticleSystemDef>();
				effect.u.vfx->name = name;
				return effect;
			}

			float high_mip_radius_inv_sq(const float (&tex_vecs)[2][2])
			{
				const auto length = [](const float* vec)
				{
					return std::sqrt(vec[0] * vec[0] + vec[1] * vec[1]);
				};

				return high_mip_radius_per_texel * std::max(length(tex_vecs[0]), length(tex_vecs[1]));
			}

			void convert_def(const FxGlassDef& def, target::FxGlassDef& new_def, utils::memory::allocator& allocator)
			{
				new_def.halfThickness = def.halfThickness;
				std::memcpy(new_def.texVecs, def.texVecs, sizeof(def.texVecs));

				new_def.color.array[0] = def.color.array[2];
				new_def.color.array[1] = def.color.array[1];
				new_def.color.array[2] = def.color.array[0];
				new_def.color.array[3] = def.color.array[3];

				new_def.material = material_reference(def.material, allocator);
				new_def.materialShattered = material_reference(def.materialShattered, allocator);
				new_def.physicsAsset = allocator.allocate<target::PhysicsAsset>();
				new_def.physicsAsset->name = glass_physics_asset;

				new_def.pieceBreakEffect = vfx_reference(piece_break_effect, allocator);
				new_def.shatterEffect = vfx_reference(shatter_effect, allocator);
				new_def.shatterSmallEffect = vfx_reference(shatter_small_effect, allocator);
				new_def.crackDecalEffect = {};

				new_def.damagedSound = damaged_sound;
				new_def.destroyedSound = destroyed_sound;
				new_def.destroyedQuietSound = destroyed_quiet_sound;

				new_def.highMipRadiusInvSq = high_mip_radius_inv_sq(def.texVecs);
				new_def.shatteredHighMipRadiusInvSq = shattered_high_mip_radius_inv_sq;
				new_def.numCrackRings = -1;
				new_def.isOpaque = false;
			}

			void convert_init_piece(const FxGlassInitPieceState& piece, target::FxGlassInitPieceState& new_piece, const unsigned short index)
			{
				std::memcpy(new_piece.frame.quat, piece.frame.quat, sizeof(piece.frame.quat));
				std::memcpy(new_piece.frame.origin, piece.frame.origin, sizeof(piece.frame.origin));
				new_piece.radius = piece.radius;
				std::memcpy(new_piece.texCoordOrigin, piece.texCoordOrigin, sizeof(piece.texCoordOrigin));
				new_piece.supportMask = piece.supportMask;
				new_piece.areaX2 = piece.areaX2;
				new_piece.lightingIndex = index;
				new_piece.defIndex = piece.defIndex;
				new_piece.vertCount = piece.vertCount;
				new_piece.fanDataCount = piece.fanDataCount;
			}
		}

		zonetool::iw7::FxWorld* convert(FxWorld* asset, utils::memory::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<target::FxWorld>();
			new_asset->name = asset->name.get();

			const auto& glass = asset->glassSys;
			auto& new_glass = new_asset->glassSys;
			new_glass.defCount = glass.defCount;
			new_glass.pieceLimit = glass.pieceLimit;
			new_glass.pieceWordCount = glass.pieceWordCount;
			new_glass.initPieceCount = glass.initPieceCount;
			new_glass.cellCount = glass.cellCount;
			new_glass.firstFreePiece = glass.firstFreePiece;
			new_glass.geoDataLimit = glass.geoDataLimit;
			new_glass.initGeoDataCount = glass.initGeoDataCount;

			new_glass.defs = allocator.allocate_array<target::FxGlassDef>(glass.defCount);
			for (auto i = 0u; i < glass.defCount; i++)
			{
				convert_def(glass.defs[i], new_glass.defs[i], allocator);
			}

			new_glass.lightingHandles = allocator.allocate_array<unsigned short>(glass.initPieceCount);
			new_glass.initPieceStates = allocator.allocate_array<target::FxGlassInitPieceState>(glass.initPieceCount);
			for (auto i = 0u; i < glass.initPieceCount; i++)
			{
				convert_init_piece(glass.initPieceStates[i], new_glass.initPieceStates[i], static_cast<unsigned short>(i));
			}

			new_glass.initGeoData = allocator.allocate_array<target::FxGlassGeometryData>(glass.initGeoDataCount);
			std::memcpy(new_glass.initGeoData, glass.initGeoData.get(), sizeof(target::FxGlassGeometryData) * glass.initGeoDataCount);

			return new_asset;
		}

		void dump(FxWorld* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw7::fx_world::dump(converted_asset);
		}
	}
}
