#include <std_include.hpp>

#include "../include.hpp"
#include "fxworld.hpp"
#include "mapents.hpp"
#include "material.hpp"
#include "techset_pairs.hpp"
#include "xmodel.hpp"

namespace zonetool::jup::converter::t10::fxworld
{
	namespace
	{
		namespace target = zonetool::t10;

		std::unordered_set<std::uint64_t> requested_effects;
		auto is_common_effect = false;

		void convert_glass_defs(const FxGlassGlobals& source, target::FxGlassGlobals& globals, utils::memory::allocator& allocator)
		{
			if (!source.defs || !source.defCount)
			{
				return;
			}

			const auto convert_material = [&](const Material* material)
			{
				return material ? name_reference<target::Material>(material->name.value, allocator) : nullptr;
			};
			const auto convert_damage_material = [&](const Material* material) -> target::Material*
			{
				const auto name = material ? material::dump_glass_damage_material(material) : 0ull;
				return name ? name_reference<target::Material>(name, allocator) : nullptr;
			};
			const auto convert_effect = [&](const FxCombinedDef& effect)
			{
				return target::FxCombinedDef{effect.particleSystemDef ? reference(effect.particleSystemDef, allocator) : nullptr};
			};

			globals.useGlassNG = 2;
			globals.unknown24 = 20.0f;
			globals.unknown28 = 20.0f;
			globals.gpuBufferSizeMB = 32;
			globals.defCount = source.defCount;
			globals.defs = allocator.allocate_array<target::FxGlassDef>(source.defCount);
			globals.distances = allocator.allocate_array<float>(source.defCount);
			for (auto i = 0u; i < source.defCount; i++)
			{
				const auto& def = source.defs[i];
				auto& converted = globals.defs[i];
				std::memcpy(&converted.halfThickness, def.unknown0, sizeof(def.unknown0));
				std::memcpy(converted.unknown0, def.unknown50, sizeof(converted.unknown0));
				std::memcpy(&converted.unknown78, def.unknown50 + sizeof(converted.unknown0), sizeof(def.unknown50) - sizeof(converted.unknown0));
				converted.unknown88 = 48.0f;
				converted.unknown8C = 0.5f;
				converted.unknown90 = 1.0f;
				converted.unknown98 = 1;
				converted.unknown99 = 2;
				converted.material = convert_material(def.material);
				converted.materialShattered = convert_material(def.materialShattered);
				converted.unknown30 = convert_damage_material(def.material);
				converted.unknown38 = convert_damage_material(def.materialShattered);
				converted.physicsAsset = def.physicsAsset ? name_reference<target::PhysicsAsset>(def.physicsAsset->name.value, allocator) : nullptr;
				converted.pieceBreakEffect = convert_effect(def.pieceBreakEffect);
				converted.shatterEffect = convert_effect(def.shatterEffect);
				converted.shatterSmallEffect = convert_effect(def.shatterSmallEffect);
				converted.crackDecalEffect = convert_effect(def.crackDecalEffect);
			}

			if (source.glassTransientLookup && source.glassTransientLookupCount)
			{
				globals.glassTransientLookupCount = source.glassTransientLookupCount;
				globals.glassTransientLookup = allocator.allocate_array<target::FxGlassTransientLookup>(source.glassTransientLookupCount);
				std::memcpy(globals.glassTransientLookup, source.glassTransientLookup, source.glassTransientLookupCount * sizeof(target::FxGlassTransientLookup));
			}
		}

		void convert_glass_system(const FxGlassSystem& source, target::FxGlassSystem& system, utils::memory::allocator& allocator)
		{
			system.firstFreePiece = source.firstFreePiece;
			system.pieceLimit = source.pieceLimit;
			system.pieceWordCount = source.pieceWordCount;
			system.activePieceCount = source.activePieceCount;
			system.geoDataLimit = source.geoDataLimit;
			system.geoDataCount = source.geoDataCount;
			system.initGeoDataCount = source.initGeoDataCount;
			system.initPieceCount = source.initPieceCount;

			system.unknown10 = allocator.allocate_array<char>(system.pieceLimit * 0x20);
			system.unknown18 = allocator.allocate_array<char>(system.pieceLimit * 0x20);
			system.unknown20 = allocator.allocate_array<char>(system.pieceLimit * 0x30);
			system.unknown28 = allocator.allocate_array<unsigned int>(system.geoDataLimit);
			system.unknown40 = allocator.allocate_array<unsigned int>(system.pieceWordCount);
			system.unknown50 = allocator.allocate_array<char>((system.pieceLimit + 15) & ~15u);
			system.unknown58 = allocator.allocate_array<float>((system.pieceLimit + 3) & ~3u);

			if (source.unknown40 && source.pieceLimit)
			{
				system.unknown38 = allocator.allocate_array<unsigned short>(source.pieceLimit);
				std::memcpy(system.unknown38, source.unknown40, source.pieceLimit * sizeof(unsigned short));
			}

			if (source.unknown60 && source.initGeoDataCount)
			{
				system.unknown60 = allocator.allocate_array<unsigned int>(source.initGeoDataCount);
				std::memcpy(system.unknown60, source.unknown60, source.initGeoDataCount * sizeof(unsigned int));
			}

			if (source.unknown78 && source.initPieceCount)
			{
				system.initPieceStates = allocator.allocate_array<target::FxGlassInitPieceState>(source.initPieceCount);
				std::memcpy(system.initPieceStates, source.unknown78, source.initPieceCount * sizeof(target::FxGlassInitPieceState));
			}

			if (source.unknown80 && source.initPieceCount)
			{
				system.initPieceGridCells = allocator.allocate_array<target::FxGlassGridCells>(source.initPieceCount);
				for (auto i = 0u; i < source.initPieceCount; i++)
				{
					system.initPieceGridCells[i] = {source.unknown80[i], 0xFFFF, 0xFFFF, 0xFFFF};
				}
			}
		}

		target::FxWorldTransientZone* convert_zone(const FxWorldTransientZone* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::FxWorldTransientZone>();
			result->name.value = asset->name.value;
			result->unknown8 = allocator.allocate<std::uint64_t>();
			std::memcpy(result->unknown10, &asset->unknown10, sizeof(result->unknown10)); // {hash, transientZoneIndex}
			convert_glass_system(asset->glassSys, result->glassSys, allocator);
			return result;
		}
	}

	void dump(FxWorld* asset)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::FxWorld>();
		result->name.value = asset->name.value;

		const auto count = std::min<std::size_t>(asset->transientZoneCount, std::size(result->transientZones));
		for (auto i = 0u; i < count; i++)
		{
			if (const auto zone = asset->transientZones[i])
			{
				result->transientZones[i] = name_reference<target::FxWorldTransientZone>(zone->name.value, allocator);
			}
		}

		convert_glass_defs(asset->glassGlob, result->glassGlob, allocator);
		convert_glass_system(asset->glassSys, result->glassSys, allocator);
		result->unknown3FD0 = asset->unknown8;
		result->transientZoneCount = asset->transientZoneCount;
		result->glassInitPieceCount = asset->glassSys.initPieceCount;
		result->glassPieceLimit = asset->glassSys.pieceLimit;
		for (auto i = 0u; i < count; i++)
		{
			if (const auto zone = asset->transientZones[i])
			{
				result->glassInitPieceCount += zone->glassSys.initPieceCount;
				result->glassPieceLimit += zone->glassSys.pieceLimit;
			}
		}

		target::fx_world::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_FXWORLD), target::get_asset_name(target::ASSET_TYPE_FXWORLD, result));
	}

	void dump(FxWorldTransientZone* asset)
	{
		utils::memory::allocator allocator;
		const auto result = convert_zone(asset, allocator);
		target::fx_world_transient_zone::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE), target::get_asset_name(target::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE, result));
	}

	void dump(GlassWorld* asset)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::GlassWorld>();
		result->name.value = asset->name.value;
		result->g_glassData = allocator.allocate<target::G_GlassData>();
		if (const auto source = asset->g_glassData)
		{
			auto& data = *result->g_glassData;
			data.pieceCount = source->pieceCount;
			data.damageToWeaken = source->damageToWeaken;
			data.damageToDestroy = source->damageToDestroy;
			if (source->glassPieces && source->pieceCount)
			{
				data.glassPieces = allocator.allocate_array<target::G_GlassPiece>(source->pieceCount);
				std::memcpy(data.glassPieces, source->glassPieces, source->pieceCount * sizeof(target::G_GlassPiece));
			}

			if (source->glassNames && source->glassNameCount)
			{
				data.glassNameCount = source->glassNameCount;
				data.glassNames = allocator.allocate_array<target::G_GlassName>(source->glassNameCount);
				for (auto i = 0u; i < source->glassNameCount; i++)
				{
					const auto& glass = source->glassNames[i];
					auto& converted = data.glassNames[i];
					converted.nameStr = glass.nameStr ? allocator.duplicate_string(glass.nameStr) : nullptr;
					converted.name = glass.name;
					converted.pieceCount = glass.pieceCount;
					converted.pieceIndices = allocator.allocate_array<unsigned short>(glass.pieceCount);
					std::memcpy(converted.pieceIndices, glass.pieceIndices, glass.pieceCount * sizeof(unsigned short));
				}
			}

			data.spatialTree = mapents::convert_spatial_tree(source->spatialTree, allocator);
		}

		target::glass_world::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_GLASSWORLD), target::get_asset_name(target::ASSET_TYPE_GLASSWORLD, result));
	}

	namespace
	{
		const MapEnts* find_map_ents()
		{
			const MapEnts* found{};
			db_enum_assets(ASSET_TYPE_MAP_ENTS, [&](void* header)
			{
				if (!found)
				{
					found = static_cast<const MapEnts*>(header);
				}
			});
			return found;
		}

		template <typename T>
		T* copy_array_bytes(const T* source, const std::size_t count, utils::memory::allocator& allocator)
		{
			if (!source || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<T>(count);
			std::memcpy(result, source, count * sizeof(T));
			return result;
		}

		target::GfxImage** convert_image_refs(GfxImage* const* images, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!images || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxImage*>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i] = images[i] ? name_reference<target::GfxImage>(images[i]->name.value, allocator) : nullptr;
			}
			return result;
		}

		target::GfxWaterTile* convert_water_tiles(const WaterWorld& world, utils::memory::allocator& allocator)
		{
			if (!world.waterTiles || !world.cellCount)
			{
				return nullptr;
			}

			const auto map_ents = find_map_ents();
			const auto has_cell_bodies = map_ents && map_ents->unknown8B8 == world.cellCount
				&& map_ents->unknown8F0 && map_ents->unknown8F8;
			const auto body_index_limit = map_ents ? map_ents->unknown8BC + map_ents->unknown8C0 : 0u;

			const auto result = allocator.allocate_array<target::GfxWaterTile>(world.cellCount);
			for (auto i = 0u; i < world.cellCount; i++)
			{
				const auto& tile = world.waterTiles[i];
				auto& converted = result[i];

				std::memcpy(converted.bodyMaskSlices, tile.bodyMaskSlices, sizeof(converted.bodyMaskSlices));
				std::ranges::fill(converted.bodyIndices, 0xFFFFFFFFu);
				if (has_cell_bodies)
				{
					const auto* cell_ref = map_ents->unknown8F0 + static_cast<std::size_t>(i) * 0x10;
					const auto body_count = static_cast<unsigned char>(cell_ref[4]);
					std::uint16_t first_body{};
					std::memcpy(&first_body, cell_ref + 8, sizeof(first_body));
					for (auto k = 0u; k < body_count && k < std::size(converted.bodyIndices); k++)
					{
						if (static_cast<unsigned int>(first_body) + k < body_index_limit)
						{
							converted.bodyIndices[k] = map_ents->unknown8F8[first_body + k];
							converted.bodyCount++;
						}
					}
				}

				std::memcpy(converted.unknown60, tile.unknown0, sizeof(converted.unknown60));
				converted.unknown80[1] = 1.0f;
				if (world.unknown50)
				{
					std::uint16_t slot5{};
					std::memcpy(&slot5, world.unknown50 + static_cast<std::size_t>(i) * 0x30 + 0x1C, sizeof(slot5));
					if (slot5 == 0xFFFFu)
					{
						converted.unknown80[1] = 0.0f;
						converted.unknown80[2] = 1.0f / 255.0f;
					}
				}

				std::memcpy(converted.unknown90, tile.unknown20, sizeof(converted.unknown90));
				converted.firstBorderLine = 0xFFFFFFFF;
			}

			return result;
		}
	}

	void dump(WaterSystem* asset)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::WaterSystem>();
		result->name.value = asset->name.value;
		result->material = asset->material ? name_reference<target::Material>(asset->material->name.value, allocator) : nullptr;
		result->image = asset->image ? name_reference<target::GfxImage>(asset->image->name.value, allocator) : nullptr;

		const auto& src = asset->world;
		auto& dst = result->world;
		std::memcpy(dst.unknown0, src.unknown0, sizeof(dst.unknown0));
		dst.tileCount = src.tileCount;
		dst.cellCount = src.cellCount;
		dst.unknown58Count = src.unknown58Count;
		dst.unknown60Count = src.unknown60Count;
		dst.unknown78Width = src.unknown78Width;
		dst.unknown78Height = src.unknown78Height;
		dst.unknown88Count = 0;

		if (src.tiles && src.tileCount)
		{
			dst.tiles = allocator.allocate_array<target::WaterWorldTile>(src.tileCount);
			for (auto i = 0u; i < src.tileCount; i++)
			{
				const auto& st = src.tiles[i];
				auto& dt = dst.tiles[i];
				std::memcpy(dt.unknown0, st.unknown0, sizeof(dt.unknown0));
				dt.unknown28Count = st.unknown28Count;
				dt.imageCount = st.imageCount;
				std::memcpy(dt.unknown24, st.unknown24, sizeof(dt.unknown24));
				dt.unknown28 = copy_array_bytes(st.unknown28, st.unknown28Count, allocator);
				dt.unknown30 = copy_array_bytes(st.unknown30, st.unknown28Count, allocator);
				dt.images = convert_image_refs(st.images, st.imageCount, allocator);
			}
		}

		dst.unknown50 = copy_array_bytes(src.unknown50, static_cast<std::size_t>(src.cellCount) * 0x30, allocator);
		dst.unknown58 = convert_image_refs(src.unknown58, src.unknown58Count, allocator);
		dst.unknown60 = convert_image_refs(src.unknown60, src.unknown60Count, allocator);

		dst.waterTiles = convert_water_tiles(src, allocator);

		const auto grid_count = static_cast<std::size_t>(src.unknown78Width) * src.unknown78Height;
		if (src.unknown78 && grid_count)
		{
			dst.unknown78 = allocator.allocate_array<unsigned int>(grid_count + 1);
			std::memcpy(dst.unknown78, src.unknown78, grid_count * sizeof(unsigned int));
			dst.unknown78[grid_count] = 0xFFFFFFFFu;
		}

		if (asset->periph)
		{
			const auto& sp = *asset->periph;
			auto* dp = allocator.allocate<target::WaterPeriph>();
			std::memcpy(dp->unknown0, sp.unknown0, sizeof(dp->unknown0));
			dp->unknown28Count = sp.unknown28Count;
			dp->unknown30Count = sp.unknown30Count;
			dp->model = sp.model ? xmodel::reference(sp.model, allocator) : nullptr;
			dp->unknown28 = copy_array_bytes(sp.unknown28, static_cast<std::size_t>(sp.unknown28Count) * 0x10, allocator);
			dp->unknown30 = copy_array_bytes(sp.unknown30, sp.unknown30Count, allocator);
			result->periph = dp;
		}

		std::memcpy(result->unknownB8, asset->unknownA8, sizeof(result->unknownB8));

		target::water_system::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_WATERSYSTEM), target::get_asset_name(target::ASSET_TYPE_WATERSYSTEM, result));
	}

	void dump(WaterVis* asset)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::WaterVis>();
		result->name.value = asset->name.value;

		std::memcpy(result->unknown8, asset->unknown8, sizeof(result->unknown8));
		std::ranges::fill(result->unknown50, 0.0331048f); // TODO: stock T10 values, no JUP field
		result->unknown68 = 1000.0f;
		result->unknown6C = asset->unknown50;
		result->unknown70 = asset->unknown54;
		result->unknown74 = 1024.0f;
		std::memcpy(result->unknown78, asset->unknown58, sizeof(result->unknown78));
		result->unknownDC = asset->unknownBC;
		result->unknownE0 = asset->unknownC0;
		std::memcpy(result->unknownE2, asset->unknownC1, sizeof(result->unknownE2));
		std::memcpy(result->unknownE8, asset->unknownC8, sizeof(result->unknownE8));

		for (auto i = 0u; i < std::size(asset->images); i++)
		{
			result->images[i] = asset->images[i] ? name_reference<target::GfxImage>(asset->images[i]->name.value, allocator) : nullptr;
		}

		for (auto i = 0u; i < std::size(asset->effects); i++)
		{
			result->effects[i].particleSystemDef = asset->effects[i].particleSystemDef
				? reference(asset->effects[i].particleSystemDef, allocator)
				: nullptr;
		}

		std::memcpy(result->unknown1F8, asset->unknown1D0, sizeof(result->unknown1F8));

		target::water_vis::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_WATERVIS), target::get_asset_name(target::ASSET_TYPE_WATERVIS, result));
	}

	namespace
	{
		void copy_curve(const ParticleCurveDef& src, target::ParticleCurveDef& dst, const bool zero_scale, utils::memory::allocator& allocator)
		{
			dst.numControlPoints = src.numControlPoints;
			dst.scale = zero_scale ? 0.0f : src.scale;
			if (src.controlPoints && src.numControlPoints > 0)
			{
				dst.controlPoints = allocator.allocate_array<target::ParticleCurveControlPointDef>(src.numControlPoints);
				std::memcpy(dst.controlPoints, src.controlPoints, static_cast<std::size_t>(src.numControlPoints) * sizeof(target::ParticleCurveControlPointDef));
			}
		}

		void make_identity_curve(target::ParticleCurveDef& dst, utils::memory::allocator& allocator)
		{
			dst.numControlPoints = 2;
			dst.scale = 0.0f;
			dst.controlPoints = allocator.allocate_array<target::ParticleCurveControlPointDef>(2);
			constexpr float pts[2][4] = {{0.0f, 1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 0.0f}};
			std::memcpy(dst.controlPoints, pts, sizeof(pts));
		}

		void convert_curve_array(const ParticleCurveDef* src_curves, const std::size_t src_count,
			std::uint8_t* dst_data, const std::size_t ptr_off, const std::size_t dst_count,
			const bool write_inline_scales, const bool skip_if_empty, utils::memory::allocator& allocator)
		{
			auto any_points = !skip_if_empty;
			for (std::size_t i = 0; i < src_count; i++)
			{
				if (src_curves[i].controlPoints && src_curves[i].numControlPoints > 0)
				{
					any_points = true;
					break;
				}
			}

			if (!any_points)
			{
				return;
			}

			auto* dst_curves = allocator.allocate_array<target::ParticleCurveDef>(dst_count);
			*reinterpret_cast<target::ParticleCurveDef**>(dst_data + ptr_off) = dst_curves;
			auto* scales = write_inline_scales ? reinterpret_cast<float*>(dst_data + ptr_off + 8) : nullptr;

			for (std::size_t i = 0; i < dst_count; i++)
			{
				if (i < src_count)
				{
					copy_curve(src_curves[i], dst_curves[i], write_inline_scales, allocator);
					if (scales)
					{
						scales[i] = src_curves[i].scale;
					}
				}
				else
				{
					make_identity_curve(dst_curves[i], allocator);
					if (scales)
					{
						scales[i] = 1.0f;
					}
				}
			}
		}

		target::Material* convert_material(const Material* source, const bool is_gpu, utils::memory::allocator& allocator)
		{
			return source ? name_reference<target::Material>(material::reference_effect_material(source, is_gpu, is_common_effect), allocator) : nullptr;
		}

		void convert_linked_assets(const std::uint16_t jup_type, const ParticleLinkedAssetListDef& src,
			target::ParticleLinkedAssetListDef& dst, utils::memory::allocator& allocator)
		{
			if (!src.assetList || src.numAssets <= 0)
			{
				return;
			}

			dst.numAssets = src.numAssets;
			dst.assetList = allocator.allocate_array<target::ParticleLinkedAssetDef>(src.numAssets);
			for (auto i = 0; i < src.numAssets; i++)
			{
				const auto& sa = src.assetList[i];
				auto& da = dst.assetList[i];
				switch (jup_type)
				{
				case 0x02:
				case 0x1A:
				case 0x42: case 0x43: case 0x44: case 0x45:
				case 0x46: case 0x47: case 0x48: case 0x49:
					da.particleSystem = sa.particleSystem ? reference(sa.particleSystem, allocator) : nullptr;
					break;
				case 0x05:
					for (auto k = 0u; k < 3u; k++)
					{
						da.decal.materials[k] = convert_material(sa.decal.materials[k], false, allocator);
					}
					break;
				case 0x0C:
				case 0x0D:
					da.lightDef = sa.lightDef ? name_reference<target::GfxLightDef>(sa.lightDef->name.value, allocator) : nullptr;
					break;
				case 0x0E:
					da.material = convert_material(sa.material, false, allocator);
					break;
				case 0x0F:
					da.mayhem = sa.mayhem ? name_reference<target::MayhemData>(sa.mayhem->name.value, allocator) : nullptr;
					break;
				case 0x11:
				case 0x21:
					da.model = sa.model ? xmodel::reference(sa.model, allocator) : nullptr;
					break;
				case 0x1C:
					da.soundAliasHash = sound_alias_hash(sa.sound);
					mapents::request_sound_alias(da.soundAliasHash);
					break;
				case 0x25:
					da.vectorField = sa.vectorField ? name_reference<target::VectorField>(sa.vectorField->name.value, allocator) : nullptr;
					break;
				case 0x34:
					da.physicsFXData.physicsFXPipeline = sa.physicsFXData.physicsFXPipeline
						? name_reference<target::PhysicsFXPipeline>(sa.physicsFXData.physicsFXPipeline->name.value, allocator) : nullptr;
					da.physicsFXData.physicsFXShape = sa.physicsFXData.physicsFXShape
						? name_reference<target::PhysicsFXShape>(sa.physicsFXData.physicsFXShape->name.value, allocator) : nullptr;
					break;
				default:
					break;
				}
			}
		}

		bool is_gpu_emitter(const ParticleEmitterDef& emitter)
		{
			for (auto s = 0; emitter.stateDefs && s < emitter.numStates; s++)
			{
				for (auto g = 0; emitter.stateDefs[s].moduleGroupDefs && g < 3; g++)
				{
					const auto& group = emitter.stateDefs[s].moduleGroupDefs[g];
					for (auto m = 0; group.moduleDefs && m < group.numModules; m++)
					{
						if (group.moduleDefs[m].moduleType == 0x08)
						{
							return true;
						}
					}
				}
			}

			return false;
		}

		const ParticleModuleInitKillWrapBox* find_wrap_box(const ParticleStateDef& state)
		{
			for (auto g = 0; state.moduleGroupDefs && g < 3; g++)
			{
				const auto& group = state.moduleGroupDefs[g];
				for (auto m = 0; group.moduleDefs && m < group.numModules; m++)
				{
					if (group.moduleDefs[m].moduleType == 0x0B)
					{
						return reinterpret_cast<const ParticleModuleInitKillWrapBox*>(group.moduleDefs[m].moduleData);
					}
				}
			}

			return nullptr;
		}

		const std::uint8_t* wrap_spawn_box(const std::uint8_t* source, const ParticleModuleInitKillWrapBox& wrap, utils::memory::allocator& allocator)
		{
			auto* box = allocator.allocate<ParticleModuleInitSpawnShapeBox>();
			std::memcpy(box, source, sizeof(*box));

			auto volume = 1.0f;
			for (auto axis = 0; axis < 3; axis++)
			{
				const auto low = wrap.m_offset.v[axis] - wrap.m_bounds.v[axis];
				const auto size = wrap.m_bounds.v[axis] * 2.0f;
				if (size <= 0.0f)
				{
					return source;
				}

				auto& min = box->m_dimensionsMin.v[axis];
				auto& max = box->m_dimensionsMax.v[axis];
				const auto shift = std::floor((min - low) / size) * size;
				min -= shift;
				max -= shift;
				if (max > low + size)
				{
					min = low;
					max = low + size;
				}

				box->m_offset.v[axis] = (min + max) * 0.5f;
				volume *= (max - min) * 0.5f;
			}

			box->m_volumeCubeRoot = std::cbrt(volume);
			return reinterpret_cast<const std::uint8_t*>(box);
		}

		void use_cpu_materials(const std::uint8_t* source, std::uint8_t* converted, utils::memory::allocator& allocator)
		{
			const auto& assets = *reinterpret_cast<const ParticleLinkedAssetListDef*>(source + 0x10);
			auto& converted_assets = *reinterpret_cast<target::ParticleLinkedAssetListDef*>(converted + 0x10);
			for (auto i = 0; assets.assetList && i < assets.numAssets; i++)
			{
				converted_assets.assetList[i].material = convert_material(assets.assetList[i].material, true, allocator);
			}
		}

		bool has_distortion(const ParticleLinkedAssetListDef& assets)
		{
			return std::ranges::any_of(std::span(assets.assetList, assets.assetList ? assets.numAssets : 0), [](const ParticleLinkedAssetDef& asset)
			{
				const auto* material = asset.material;
				return material && (techset_pairs::is_distortion_material(bare_hash(material->name.value))
					|| (material->techniqueSet && techset_pairs::is_distortion_techset(bare_hash(material->techniqueSet->name.value))));
			});
		}

		bool map_jup_module_type(const std::uint16_t jup_type, std::uint16_t& t10_type)
		{
			if (jup_type == 0x08 || jup_type == 0x26 || jup_type == 0x27)
			{
				return false;
			}
			if (jup_type <= 0x0A) { t10_type = jup_type; return true; }
			if (jup_type <= 0x11) { t10_type = static_cast<std::uint16_t>(jup_type + 1); return true; }
			if (jup_type <= 0x23) { t10_type = static_cast<std::uint16_t>(jup_type + 2); return true; }
			if (jup_type == 0x24) { t10_type = 0x28; return true; }
			if (jup_type == 0x25) { t10_type = 0x29; return true; }
			if (jup_type <= 0x2D) { t10_type = static_cast<std::uint16_t>(jup_type + 3); return true; }
			if (jup_type <= 0x49) { t10_type = static_cast<std::uint16_t>(jup_type + 4); return true; }
			return false;
		}

		const std::uint8_t* make_size_uniform(const std::uint16_t jup_type, const std::uint8_t* src, utils::memory::allocator& allocator)
		{
			if (!src)
			{
				return nullptr;
			}

			const auto duplicate = [&](const std::size_t size)
			{
				auto* copy = allocator.allocate_array<std::uint8_t>(size);
				std::memcpy(copy, src, size);
				return copy;
			};

			switch (jup_type)
			{
			case 0x01: // InitAttributes
			case 0x3C: // SizeLerp
			{
				auto* copy = duplicate(jup_type == 0x01 ? 0x90 : 0x30);
				for (const auto offset : {0x10, 0x20})
				{
					auto* size = reinterpret_cast<float*>(copy + offset);
					size[1] = size[0];
					size[2] = size[0];
				}
				return copy;
			}
			case 0x3B: // SizeGraph
			{
				auto* copy = duplicate(0x90);
				auto* curves = reinterpret_cast<ParticleCurveDef*>(copy + 0x10);
				curves[1] = curves[2] = curves[0];
				curves[4] = curves[5] = curves[3];
				return copy;
			}
			default:
				return src;
			}
		}

		const std::uint8_t* reset_size(const std::uint16_t jup_type, const std::uint8_t* src, utils::memory::allocator& allocator)
		{
			if (!src || jup_type != 0x01)
			{
				return src;
			}

			auto* copy = allocator.allocate_array<std::uint8_t>(0x90);
			std::memcpy(copy, src, 0x90);
			for (const auto offset : {0x10, 0x20})
			{
				auto* size = reinterpret_cast<float*>(copy + offset);
				size[0] = size[1] = size[2] = 1.0f;
			}

			return copy;
		}

		std::uint8_t* convert_module_data(const std::uint16_t jup_type, const std::uint8_t* src, utils::memory::allocator& allocator)
		{
			if (!src)
			{
				return nullptr;
			}

			auto alloc = [&](const std::size_t sz) -> std::uint8_t*
			{
				return allocator.allocate_array<std::uint8_t>(sz);
			};

			const auto sc = [&](const std::size_t off) -> const ParticleCurveDef*
			{
				return reinterpret_cast<const ParticleCurveDef*>(src + off);
			};

			switch (jup_type)
			{
			case 0x00: // InitAtlas: 0x30 -> 0x30, curves@0x18 (2) + scales@0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x10);
				convert_curve_array(sc(0x10), 2, dst, 0x18, 2, true, false, allocator);
				return dst;
			}
			case 0x01: // InitAttributes: 0x90 -> 0x90, inline curves@0x70, 0x80
			{
				auto* dst = alloc(0x90);
				std::memcpy(dst, src, 0x70);
				*reinterpret_cast<float*>(dst + 0x08) = 1.0f;
				copy_curve(sc(0x70)[0], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x70), false, allocator);
				copy_curve(sc(0x70)[1], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x80), false, allocator);
				return dst;
			}
			case 0x02: // InitBeam: 0x150 -> 0x160
			{
				auto* dst = alloc(0x160);
				std::memcpy(dst, src, 0xD0);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x08),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x08), allocator);
				convert_curve_array(sc(0xD0), 1, dst, 0xD0, 1, true, false, allocator);
				return dst;
			}
			case 0x03: case 0x04: case 0x06: case 0x10: case 0x16: case 0x17: case 0x1B: case 0x31:
			{
				auto* dst = alloc(0x10);
				std::memcpy(dst, src, 0x10);
				return dst;
			}
			case 0x05: // InitDecal: 0x30 -> 0x30
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x30);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x10),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x10), allocator);
				return dst;
			}
			case 0x07: // InitFlare: 0x90 -> 0x70, curves@0x50 (4) + scales@0x58
			{
				auto* dst = alloc(0x70);
				std::memcpy(dst, src, 0x50);
				convert_curve_array(sc(0x50), 4, dst, 0x50, 4, true, false, allocator);
				return dst;
			}
			case 0x09: // InitGeoTrail: 0x60 -> 0x40
			{
				auto* dst = alloc(0x40);
				std::memcpy(dst, src, 0x40);
				return dst;
			}
			case 0x0A: // InitGPURibbon: 0x50 -> 0x50
			{
				auto* dst = alloc(0x50);
				std::memcpy(dst, src, 0x50);
				return dst;
			}
			case 0x0B: case 0x12: case 0x15: case 0x2B: case 0x2E: case 0x35: case 0x3C:
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x30);
				return dst;
			}
			case 0x0C: // InitLightOmni: 0x60 -> 0x70 (gobo/gobo_data null)
			{
				auto* dst = alloc(0x70);
				std::memcpy(dst, src, 0x60);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x08),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x08), allocator);
				return dst;
			}
			case 0x0D: // InitLightSpot: 0x60 -> 0x80, m_fovCollimation@0x34
			{
				auto* dst = alloc(0x80);
				std::memcpy(dst, src, 0x2C);
				std::memcpy(dst + 0x34, src + 0x2C, 0x34);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x08),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x08), allocator);
				return dst;
			}
			case 0x0E: // InitMaterial: 0x110 -> 0x110
			{
				auto* dst = alloc(0x110);
				std::memcpy(dst, src, 0x110);
				*reinterpret_cast<std::uint32_t*>(dst + 0x5C) = 0; // effect class none, TODO: convert classes of maps with a PBG block
				*reinterpret_cast<float*>(dst + 0xE4) = 1.0f;
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x10),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x10), allocator);
				if (has_distortion(*reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x10)))
				{
					reinterpret_cast<target::ParticleModuleInitMaterial*>(dst)->unknownDC &= ~target::PARTICLE_MATERIAL_FLAG_CAMERA_OFFSET; // jup distortion.hlsl ignores it
				}
				return dst;
			}
			case 0x0F: // InitMayhem: 0x40 -> 0x30, curves@0x08 (2) + scales@0x10, linked JUP+0x30 -> T10+0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 2, dst, 0x08, 2, true, false, allocator);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x30),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x20), allocator);
				return dst;
			}
			case 0x11: case 0x14: case 0x1C: case 0x34:
			{
				auto* dst = alloc(0x20);
				std::memcpy(dst, src, 0x20);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x10),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x10), allocator);
				return dst;
			}
			case 0x13: case 0x18: case 0x24: case 0x28:
			{
				auto* dst = alloc(0x20);
				std::memcpy(dst, src, 0x20);
				return dst;
			}
			case 0x19: // InitRotation3D: 0x70 -> 0x70, inline curves@0x50, 0x60
			{
				auto* dst = alloc(0x70);
				std::memcpy(dst, src, 0x50);
				copy_curve(sc(0x50)[0], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x50), false, allocator);
				copy_curve(sc(0x50)[1], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x60), false, allocator);
				return dst;
			}
			case 0x1A: // InitRunner: 0x60 -> 0x60
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x60);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x50),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x50), allocator);
				return dst;
			}
			case 0x1D: // InitSpawn: 0x20 -> 0x20, +0x04 = 1.0f, curves@0x10 (1) + scale@0x18
			{
				auto* dst = alloc(0x20);
				std::memcpy(dst, src, 0x10);
				*reinterpret_cast<float*>(dst + 0x04) = 1.0f;
				convert_curve_array(sc(0x10), 1, dst, 0x10, 1, true, false, allocator);
				return dst;
			}
			case 0x1E: // InitSpawnShapeBox: 0xC0 -> 0x60, curves@0x50 (6)
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x50);
				convert_curve_array(sc(0x50), 6, dst, 0x50, 6, false, true, allocator);
				return dst;
			}
			case 0x1F: // InitSpawnShapeCylinder: 0xA0 -> 0x60, curves@0x50 (5)
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x50);
				convert_curve_array(sc(0x50), 5, dst, 0x50, 5, false, true, allocator);
				return dst;
			}
			case 0x20: // InitSpawnShapeEllipsoid: 0xB0 -> 0x60, curves@0x50 (6)
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x50);
				convert_curve_array(sc(0x50), 6, dst, 0x50, 6, false, true, allocator);
				return dst;
			}
			case 0x21: // InitSpawnShapeMesh: 0x80 -> 0x60, mesh data@0x40, curves@0x50 (3)
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x50);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x30),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x30), allocator);
				copy_curve(sc(0x40)[0], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x40), false, allocator);
				convert_curve_array(sc(0x50), 3, dst, 0x50, 3, false, true, allocator);
				return dst;
			}
			case 0x22: // 0xB0 -> 0x70, inline curve@0x40, curves@0x50 (6)
			{
				auto* dst = alloc(0x70);
				std::memcpy(dst, src, 0x40);
				copy_curve(sc(0x40)[0], *reinterpret_cast<target::ParticleCurveDef*>(dst + 0x40), false, allocator);
				convert_curve_array(sc(0x50), 6, dst, 0x50, 6, false, true, allocator);
				return dst;
			}
			case 0x23: // InitSpawnShapeSphere: 0x80 -> 0x40, curves@0x38 (4)
			{
				auto* dst = alloc(0x40);
				std::memcpy(dst, src, 0x38);
				convert_curve_array(sc(0x40), 4, dst, 0x38, 4, false, true, allocator);
				return dst;
			}
			case 0x25: // InitVectorField: 0x30 -> 0x20, linked JUP+0x20 -> T10+0x10
			{
				auto* dst = alloc(0x20);
				std::memcpy(dst, src, 0x10);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x20),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x10), allocator);
				return dst;
			}
			case 0x29: // AttractorGraph: 0xB0 -> 0x60, curves@0x10 (8) + scales@0x18
			{
				auto* dst = alloc(0x60);
				std::memcpy(dst, src, 0x10);
				convert_curve_array(sc(0x10), 8, dst, 0x10, 8, true, false, allocator);
				return dst;
			}
			case 0x2A: // ColorGraph: 0x90 -> 0x30, curves@0x08 (8) + scales@0x10
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 8, dst, 0x08, 8, true, false, allocator);
				return dst;
			}
			case 0x2C: case 0x30: case 0x32: case 0x37: case 0x3D: case 0x40: // 2-curve graphs: 0x30 -> 0x20
			{
				auto* dst = alloc(0x20);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 2, dst, 0x08, 2, true, false, allocator);
				return dst;
			}
			case 0x2D: // EmissiveGraph: 0xB0 -> 0x40, curves@0x08 (10) + scales@0x10
			{
				auto* dst = alloc(0x40);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 10, dst, 0x08, 10, true, false, allocator);
				return dst;
			}
			case 0x2F: // ForceGraph: 0x90 -> 0x50, curves@0x30 (6) + scales@0x38
			{
				auto* dst = alloc(0x50);
				std::memcpy(dst, src, 0x30);
				convert_curve_array(sc(0x30), 6, dst, 0x30, 6, true, false, allocator);
				return dst;
			}
			case 0x33: // ParentVelocityGraph: 0x40 -> 0x30, curves@0x08 (2) + scales@0x10, tail JUP+0x30 -> T10+0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 2, dst, 0x08, 2, true, false, allocator);
				std::memcpy(dst + 0x20, src + 0x30, 0x10);
				return dst;
			}
			case 0x36: case 0x38: // PositionGraph/RotationGraph3D: 0x70 -> 0x30, curves@0x08 (6) + scales@0x10
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 6, dst, 0x08, 6, true, false, allocator);
				return dst;
			}
			case 0x39: // ScaleByDistance: 0x30 -> 0x30, curves@0x18 (2) + scales@0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 2, dst, 0x18, 2, true, false, allocator);
				return dst;
			}
			case 0x3A: // ShaderGraph: 0xD0 -> 0x40, curves@0x08 (12) + scales@0x10
			{
				auto* dst = alloc(0x40);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 12, dst, 0x08, 12, true, false, allocator);
				return dst;
			}
			case 0x3B: case 0x3E: // SizeGraph/VelocityGraph: 0x90 -> 0x50, curves@0x08 (6) + scales@0x10, tail JUP+0x70 -> T10+0x30
			{
				auto* dst = alloc(0x50);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 6, dst, 0x08, 6, true, false, allocator);
				std::memcpy(dst + 0x30, src + 0x70, 0x20);
				return dst;
			}
			case 0x3F: // VectorFieldGraph: 0x30 -> 0x30, +0x04 = FLT_MAX, +0x10 = JUP+0x04, curves@0x18 (3) + scales@0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x04);
				*reinterpret_cast<std::uint32_t*>(dst + 0x04) = 0x7F7FFFFFu;
				std::memcpy(dst + 0x10, src + 0x04, 0x04);
				convert_curve_array(sc(0x10), 2, dst, 0x18, 3, true, false, allocator);
				return dst;
			}
			case 0x41: // WaterAdvection: 0x50 -> 0x30, curves@0x18 (4) + scales@0x20
			{
				auto* dst = alloc(0x30);
				std::memcpy(dst, src, 0x08);
				convert_curve_array(sc(0x10), 4, dst, 0x18, 4, true, false, allocator);
				return dst;
			}
			case 0x42: case 0x45: case 0x46: case 0x47: case 0x48: case 0x49:
			{
				auto* dst = alloc(0x80);
				std::memcpy(dst, src, 0x80);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x50),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x50), allocator);
				return dst;
			}
			case 0x43: case 0x44:
			{
				auto* dst = alloc(0x70);
				std::memcpy(dst, src, 0x70);
				convert_linked_assets(jup_type, *reinterpret_cast<const ParticleLinkedAssetListDef*>(src + 0x50),
					*reinterpret_cast<target::ParticleLinkedAssetListDef*>(dst + 0x50), allocator);
				return dst;
			}
			default:
				return nullptr;
			}
		}

		std::uint64_t convert_data_flags(const std::uint32_t jup_flags, const bool has_light)
		{
			std::uint64_t out = jup_flags & 0x7FFu; // bits 0..10
			out |= static_cast<std::uint64_t>(jup_flags & 0x0FFFF800u) << 1; // bits 11..27 -> 12..28
			out |= static_cast<std::uint64_t>(jup_flags & 0xF0000000u) << 3; // bits 28..31 -> 31..34
			if (has_light)
			{
				out |= 1ull << 30;
			}
			return out;
		}

		std::uint32_t convert_emitter_flags(const std::uint32_t flags)
		{
			return (flags & 0x7FFFFu) | ((flags >> 1) & 0xFFF80000u);
		}

		void convert_graph(const ParticleSystemGraph& src, target::ParticleSystemGraph& dst, utils::memory::allocator& allocator)
		{
			dst.numUnknown0 = src.numUnknown0;
			dst.numUnknown8 = src.numUnknown8;
			dst.numNodes = src.numNodes;
			if (src.unknown0 && src.numUnknown0)
			{
				dst.unknown0 = allocator.allocate_array<unsigned short>(src.numUnknown0);
				std::memcpy(dst.unknown0, src.unknown0, src.numUnknown0 * sizeof(unsigned short));
			}
			if (src.unknown8 && src.numUnknown8)
			{
				dst.unknown8 = allocator.allocate_array<unsigned short>(src.numUnknown8);
				std::memcpy(dst.unknown8, src.unknown8, src.numUnknown8 * sizeof(unsigned short));
			}
			if (src.unknown10 && src.numUnknown0)
			{
				dst.unknown10 = allocator.allocate_array<unsigned short>(src.numUnknown0);
				std::memcpy(dst.unknown10, src.unknown10, src.numUnknown0 * sizeof(unsigned short));
			}
			if (src.unknown18 && src.numUnknown8)
			{
				dst.unknown18 = allocator.allocate_array<unsigned short>(src.numUnknown8);
				std::memcpy(dst.unknown18, src.unknown18, src.numUnknown8 * sizeof(unsigned short));
			}
			if (src.nodes && src.numNodes)
			{
				dst.nodes = allocator.allocate_array<target::ParticleGraphNode>(src.numNodes);
				for (auto i = 0u; i < src.numNodes; i++)
				{
					const auto& sn = src.nodes[i];
					auto& dn = dst.nodes[i];
					const auto& se = sn.data.expression;
					auto& de = dn.data.expression;
					de.numUnknown0 = se.numUnknown0;
					de.numStrings = se.numStrings;
					de.numNodes = se.numNodes;
					if (se.unknown0 && se.numUnknown0)
					{
						de.unknown0 = allocator.allocate_array<unsigned int>(se.numUnknown0);
						std::memcpy(de.unknown0, se.unknown0, se.numUnknown0 * sizeof(unsigned int));
					}
					if (se.strings && se.numStrings)
					{
						de.strings = allocator.allocate_array<const char*>(se.numStrings);
						for (auto j = 0u; j < se.numStrings; j++)
						{
							de.strings[j] = se.strings[j] ? allocator.duplicate_string(se.strings[j]) : nullptr;
						}
					}
					if (se.nodes && se.numNodes)
					{
						de.nodes = allocator.allocate_array<target::ParticleGraphExpressionNode*>(se.numNodes);
						for (auto j = 0u; j < se.numNodes; j++)
						{
							if (!se.nodes[j]) continue;
							auto* en = allocator.allocate<target::ParticleGraphExpressionNode>();
							en->count = se.nodes[j]->count;
							en->type = se.nodes[j]->type;
							if (se.nodes[j]->data && (en->type == 1 || en->type == 2))
							{
								const auto bytes = (en->type == 1 ? 0x10ull : 0x20ull) * en->count;
								en->data = allocator.allocate_array<std::uint8_t>(bytes);
								std::memcpy(en->data, se.nodes[j]->data, bytes);
							}
							de.nodes[j] = en;
						}
					}
					dn.data.numUnknown20 = sn.data.numUnknown20;
					dn.data.numUnknown28 = sn.data.numUnknown28;
					if (sn.data.unknown20 && sn.data.numUnknown20)
					{
						dn.data.unknown20 = allocator.allocate_array<unsigned int>(sn.data.numUnknown20);
						std::memcpy(dn.data.unknown20, sn.data.unknown20, sn.data.numUnknown20 * sizeof(unsigned int));
					}
					if (sn.data.unknown28 && sn.data.numUnknown28)
					{
						dn.data.unknown28 = allocator.allocate_array<unsigned short>(sn.data.numUnknown28);
						std::memcpy(dn.data.unknown28, sn.data.unknown28, sn.data.numUnknown28 * sizeof(unsigned short));
					}
					dn.outputs.numUnknown0 = sn.outputs.numUnknown0;
					dn.outputs.numUnknown8 = sn.outputs.numUnknown8;
					if (sn.outputs.unknown0 && sn.outputs.numUnknown0)
					{
						dn.outputs.unknown0 = allocator.allocate_array<unsigned int>(sn.outputs.numUnknown0);
						std::memcpy(dn.outputs.unknown0, sn.outputs.unknown0, sn.outputs.numUnknown0 * sizeof(unsigned int));
					}
					if (sn.outputs.unknown8 && sn.outputs.numUnknown8)
					{
						dn.outputs.unknown8 = allocator.allocate_array<unsigned int>(sn.outputs.numUnknown8);
						std::memcpy(dn.outputs.unknown8, sn.outputs.unknown8, sn.outputs.numUnknown8 * sizeof(unsigned int));
					}
				}
			}
		}
	}

	target::ParticleSystemDef* reference(const ParticleSystemDef* asset, utils::memory::allocator& allocator)
	{
		requested_effects.insert(bare_hash(asset->name.value));
		return name_reference<target::ParticleSystemDef>(asset->name.value, allocator);
	}

	void dump_missing_jup_effects()
	{
		is_common_effect = true;
		const auto _ = gsl::finally([]
		{
			is_common_effect = false;
			requested_effects.clear();
		});

		const auto remove_dumped = []
		{
			std::erase_if(requested_effects, [](const std::uint64_t hash)
			{
				return has_csv_row(target::type_to_string(target::ASSET_TYPE_VFX), xhash_name(XHash{hash}));
			});
		};

		remove_dumped();
		for (auto previous = std::numeric_limits<std::size_t>::max(); !requested_effects.empty() && requested_effects.size() != previous;)
		{
			previous = requested_effects.size();
			visit_common_assets(ASSET_TYPE_VFX, [] { return requested_effects.empty(); }, [&](void* header)
			{
				const auto effect = static_cast<ParticleSystemDef*>(header);
				if (requested_effects.contains(bare_hash(effect->name.value)))
				{
					dump(effect);
					remove_dumped();
				}
			});
		}

		for (const auto hash : requested_effects)
		{
			ZONETOOL_WARNING("vfx \"%s\" was not found in the JUP common zones", xhash_name(XHash{hash}).data());
		}
	}

	void dump(ParticleSystemDef* asset)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::ParticleSystemDef>();
		result->name.value = asset->name.value;
		result->version = asset->version;

		// ParticleSystemDef +0x18..+0x3F: copy +0x18..+0x1B, insert +0x1C = 12, shift JUP +0x1C..+0x3B -> T10 +0x20..+0x3F
		std::memcpy(result->unknown18, asset->unknown18, 4);
		*reinterpret_cast<std::uint32_t*>(result->unknown18 + 4) = 12u;
		std::memcpy(result->unknown18 + 8, asset->unknown18 + 4, 0x1E);
		result->numScriptStrings = asset->numScriptStrings;
		if (asset->scriptStrings && asset->numScriptStrings)
		{
			result->scriptStrings = allocator.allocate_array<scr_string_t>(asset->numScriptStrings);
			std::memcpy(result->scriptStrings, asset->scriptStrings, asset->numScriptStrings * sizeof(scr_string_t));
		}
		std::memcpy(result->unknown48, asset->unknown48, sizeof(result->unknown48));
		convert_graph(asset->graph, result->graph, allocator);

		const auto vfx_name = xhash_name(asset->name);
		std::vector<int> kept_emitters;
		if (asset->emitterDefs && asset->numEmitters > 0)
		{
			for (auto i = 0; i < asset->numEmitters; i++)
			{
				const auto& se = asset->emitterDefs[i];
				auto is_volumetric = false;
				if (se.stateDefs && se.numStates > 0)
				{
					for (auto s = 0; s < se.numStates; s++)
					{
						if (se.stateDefs[s].elementType >= 15)
						{
							is_volumetric = true;
							break;
						}
					}
				}
				if (is_volumetric)
				{
					ZONETOOL_WARNING("vfx \"%s\": volumetric emitter %i is not converted", vfx_name.data(), i);
				}
				else
				{
					kept_emitters.push_back(i);
				}
			}
		}

		result->numEmitters = static_cast<int>(kept_emitters.size());
		if (!kept_emitters.empty())
		{
			result->emitterDefs = allocator.allocate_array<target::ParticleEmitterDef>(kept_emitters.size());
			for (std::size_t out_i = 0; out_i < kept_emitters.size(); out_i++)
			{
				const auto& se = asset->emitterDefs[kept_emitters[out_i]];
				auto& de = result->emitterDefs[out_i];
				auto* dp = allocator.allocate<target::ParticleEmitterProperties>();
				de.properties = dp;

				auto* deb = reinterpret_cast<std::uint8_t*>(&de);
				auto* dpb = reinterpret_cast<std::uint8_t*>(dp);
				const auto* seb = reinterpret_cast<const std::uint8_t*>(&se);

				// EmitterDef fields (proven across 1,901 stock T10 emitters)
				std::memcpy(deb + 0x10, seb + 0x0C, 8); // particleSpawnRate
				de.numStates = se.numStates;
				*reinterpret_cast<unsigned int*>(deb + 0x1C) = se.particleCountMax;
				std::memcpy(deb + 0x20, seb + 0x14, 16); // particleLife + particleDelay
				std::memcpy(deb + 0x30, seb + 0x44, 8); // spawnRangeSq
				*reinterpret_cast<int*>(deb + 0x38) = se.randomSeed;
				*reinterpret_cast<float*>(deb + 0x3C) = se.spawnFrustumCullRadius;
				auto eflags = se.flags;

				// EmitterProperties fields
				std::memcpy(dpb + 0x00, seb + 0x28, 8); // particleBurstCount
				std::memcpy(dpb + 0x08, seb + 0x30, 8); // emitterLife
				std::memcpy(dpb + 0x10, seb + 0x38, 8); // emitterDelay
				*reinterpret_cast<float*>(dpb + 0x18) = se.fadeOutMaxDistance;
				copy_curve(se.fadeCurveDef, dp->fadeCurveDef, false, allocator);
				std::memcpy(dpb + 0x30, seb + 0x70, 16); // groupIDs[4]
				std::memcpy(dpb + 0x40, seb + 0x80, 8); // emitByDistanceDensity
				*reinterpret_cast<float*>(dpb + 0x58) = -1.0f;
				std::memcpy(dpb + 0x5C, seb + 0x6C, 4); // gravityOptions/instanceAction/instancePool

				auto has_light = false;
				const auto had_compute = is_gpu_emitter(se);
				if (se.stateDefs && se.numStates > 0)
				{
					de.stateDefs = allocator.allocate_array<target::ParticleStateDef>(se.numStates);
					for (auto s = 0; s < se.numStates; s++)
					{
						const auto& ss = se.stateDefs[s];
						auto& ds = de.stateDefs[s];
						const auto* wrap_box = had_compute ? find_wrap_box(ss) : nullptr;
						ds.elementType = ss.elementType;
						ds.flags = ss.flags;
						if (ss.moduleGroupDefs)
						{
							ds.moduleGroupDefs = allocator.allocate_array<target::ParticleModuleGroupDef>(3);
							for (auto g = 0; g < 3; g++)
							{
								const auto& sg = ss.moduleGroupDefs[g];
								auto& dg = ds.moduleGroupDefs[g];
								dg.disabled = sg.disabled;
								if (!sg.moduleDefs || sg.numModules <= 0)
								{
									continue;
								}

								std::vector<target::ParticleModuleDef> converted_mods;
								converted_mods.reserve(sg.numModules);
								for (auto m = 0; m < sg.numModules; m++)
								{
									const auto& sm = sg.moduleDefs[m];
									if (sm.moduleType == 0x08)
									{
										continue;
									}
									if (sm.moduleType == 0x0C || sm.moduleType == 0x0D)
									{
										has_light = true;
									}

									std::uint16_t t10_type{};
									if (!map_jup_module_type(sm.moduleType, t10_type))
									{
										ZONETOOL_WARNING("vfx \"%s\": particle module 0x%X is not converted", vfx_name.data(), sm.moduleType);
										continue;
									}

									const auto* source_data = sm.moduleData;
									if (ds.elementType == target::PARTICLE_ELEMENT_TYPE_MODEL)
									{
										source_data = make_size_uniform(sm.moduleType, source_data, allocator); // t10 scales models per axis (0x855C0D0)
									}
									else if (ds.elementType == target::PARTICLE_ELEMENT_TYPE_MAYHEM)
									{
										if (sm.moduleType == 0x3B || sm.moduleType == 0x3C)
										{
											continue;
										}

										source_data = reset_size(sm.moduleType, source_data, allocator); // t10 scales mayhem by size (0x85585F9)
									}

									if (wrap_box && source_data && sm.moduleType == 0x1E)
									{
										source_data = wrap_spawn_box(source_data, *wrap_box, allocator); // t10 CPU wrap snaps to the far plane (0x85B6F23)
									}

									auto* mdata = convert_module_data(sm.moduleType, source_data, allocator);
									if (!mdata)
									{
										ZONETOOL_WARNING("vfx \"%s\": particle module 0x%X has no data converter", vfx_name.data(), sm.moduleType);
										continue;
									}

									if (had_compute && sm.moduleType == 0x0E)
									{
										use_cpu_materials(sm.moduleData, mdata, allocator);
									}

									target::ParticleModuleDef dm{};
									dm.moduleData = mdata;
									dm.moduleType = t10_type;
									dm.numUnknown8 = sm.numUnknown8;
									dm.unknown11 = sm.unknown11;
									std::memcpy(dm.unknown14, sm.unknown14, sizeof(dm.unknown14));
									if (sm.unknown8 && sm.numUnknown8)
									{
										dm.unknown8 = allocator.allocate_array<unsigned int>(sm.numUnknown8);
										std::memcpy(dm.unknown8, sm.unknown8, sm.numUnknown8 * sizeof(unsigned int));
									}
									converted_mods.push_back(dm);
								}

								dg.numModules = static_cast<int>(converted_mods.size());
								if (!converted_mods.empty())
								{
									dg.moduleDefs = allocator.allocate_array<target::ParticleModuleDef>(converted_mods.size());
									std::memcpy(dg.moduleDefs, converted_mods.data(), converted_mods.size() * sizeof(target::ParticleModuleDef));
								}
							}
						}
					}
				}

				if (had_compute)
				{
					ZONETOOL_WARNING("vfx \"%s\": GPU emitter %i becomes a CPU emitter", vfx_name.data(), kept_emitters[out_i]);
					eflags &= ~0x10000000u;
				}
				*reinterpret_cast<unsigned int*>(deb + 0x40) = convert_emitter_flags(eflags);
				dp->unknown60 = se.unknown95;
				*reinterpret_cast<std::uint64_t*>(dpb + 0x50) = convert_data_flags(se.m_dataFlags, has_light);

				de.numUnknown50 = se.numUnknown98;
				if (se.unknown98 && se.numUnknown98)
				{
					de.unknown50 = allocator.allocate_array<unsigned int>(se.numUnknown98);
					std::memcpy(de.unknown50, se.unknown98, se.numUnknown98 * sizeof(unsigned int));
				}
				de.numUnknown58 = se.numUnknownA0;
				if (se.unknownA0 && se.numUnknownA0 > 0)
				{
					de.unknown58 = allocator.allocate_array<unsigned int>(se.numUnknownA0);
					std::memcpy(de.unknown58, se.unknownA0, static_cast<std::size_t>(se.numUnknownA0) * sizeof(unsigned int));
				}

				*reinterpret_cast<unsigned int*>(deb + 0x64) = static_cast<unsigned int>(out_i);
				*reinterpret_cast<float*>(deb + 0x6C) = 1.0f;
			}
		}

		target::vfx::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VFX), target::get_asset_name(target::ASSET_TYPE_VFX, result));
	}
}
