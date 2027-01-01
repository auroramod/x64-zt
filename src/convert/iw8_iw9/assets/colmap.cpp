#include <std_include.hpp>

#include "../include.hpp"
#include "colmap.hpp"
#include "havok.hpp"
#include "material.hpp"

#include <iw8/zone/loader.hpp>
#include <io/game_files.hpp>

namespace zonetool::iw8::converter::iw9::colmap
{
	namespace
	{
		std::vector<std::string> collect_collision_tile_shapes(const std::string& map)
		{
			std::vector<std::string> shapes;
			for (auto i = 0u; i < 1024u; i++)
			{
				const auto zone_name = std::format("{}_cg_{:05}_tr", map, i);
				const auto path = game_files::find_zone(zone_name);
				if (!path)
				{
					continue;
				}

				std::error_code ec;
				const auto sz = std::filesystem::file_size(*path, ec);
				if (!ec && sz <= 50000)
				{
					continue;
				}

				const auto database = db_create();
				db_scope scope(*database);
				const auto zone = zonetool::iw8::load_zone(*path);
				for (const auto& entry : zone->assets)
				{
					if (entry.referenced || entry.type != ASSET_TYPE_COLLISION_TILE)
					{
						continue;
					}

					const auto* tile = static_cast<const CollisionTile*>(entry.header);
					if (tile && tile->havokTileShapeData && tile->havokTileShapeDataSize)
					{
						shapes.emplace_back(tile->havokTileShapeData, tile->havokTileShapeDataSize);
					}
				}
			}

			return shapes;
		}
	}

	void dump(clipMap_t* asset)
	{
		const auto name = map_name(asset->name);
		const auto tile_shapes = collect_collision_tile_shapes(name);
		std::vector<std::string_view> tile_views;
		tile_views.reserve(tile_shapes.size());
		for (const auto& s : tile_shapes)
		{
			tile_views.emplace_back(s);
		}

		const auto data = havok::convert_world_shape_list(
			std::string_view(asset->havokWorldShapeData, asset->havokWorldShapeDataSize),
			tile_views, asset->name, havok::type_storage::inline_types);
		if (!data)
		{
			ZONETOOL_WARNING("col_map \"%s\" has no world collision", asset->name);
		}

		std::string havok_data(data.value_or(std::string{}));
		utils::memory::allocator allocator;
		GfxImage* sky_image = nullptr;
		const Material* sky_material_src = nullptr;
		if (const auto* world = static_cast<const GfxWorld*>(db_find_asset(ASSET_TYPE_GFXWORLD, asset->name)))
		{
			auto best_zone = std::numeric_limits<unsigned short>::max();
			auto best_extent = -1.0f;
			for (auto i = 0u; world->surfaces.surfaces && i < world->surfaces.count; i++)
			{
				const auto& surface = world->surfaces.surfaces[i];
				const auto* mat = surface.material;
				if (!mat || (mat->surfaceFlags & SURFACE_FLAG_SKY) == 0 || !mat->textureTable)
				{
					continue;
				}

				GfxImage* candidate = nullptr;
				GfxImage* fallback = nullptr;
				for (auto j = 0; j < mat->textureCount; j++)
				{
					const auto& tex = mat->textureTable[j];
					if (!tex.image || !tex.image->name)
					{
						continue;
					}

					if (tex.index == MATERIAL_TEXTURE_SKY)
					{
						candidate = tex.image;
						break;
					}

					if (tex.index == MATERIAL_TEXTURE_LAYER_COLOR && !fallback)
					{
						fallback = tex.image;
					}
				}

				if (!candidate)
				{
					candidate = fallback;
				}

				if (!candidate)
				{
					continue;
				}

				auto extent = 0.0f;
				if (world->surfaces.surfaceBounds)
				{
					const auto& half = world->surfaces.surfaceBounds[i].bounds.halfSize;
					extent = half[0] + half[1] + half[2];
				}

				const auto better_zone = surface.transientZone < best_zone;
				const auto same_zone_larger = surface.transientZone == best_zone && extent > best_extent;
				if (!sky_image || better_zone || same_zone_larger)
				{
					sky_image = candidate;
					sky_material_src = mat;
					best_zone = surface.transientZone;
					best_extent = extent;
				}
			}
		}

		if (!sky_image)
		{
			sky_image = static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, ("sky_" + name).data()));
		}
		const auto sky_material = material::dump_sky_material(sky_image, allocator, sky_material_src);

		zonetool::iw9::MapEnts map_ents{};
		map_ents.name = zonetool::iw9::xhash_named(name);

		const auto stage_count = asset->stages && asset->stageCount ? static_cast<std::size_t>(asset->stageCount) : std::size_t{1};
		std::vector<zonetool::iw9::ClipMapUnknown18> stages(stage_count);
		for (std::size_t i = 0; i < stage_count; i++)
		{
			auto& out = stages[i];
			std::fill_n(out.bounds.mins, 3, FLT_MAX);
			std::fill_n(out.bounds.maxs, 3, -FLT_MAX);
			out.material = sky_material;
			if (asset->stages && i < asset->stageCount)
			{
				out.sunPrimaryLightIndex = asset->stages[i].sunPrimaryLightIndex;
				std::memcpy(out.skyRotationAngles, asset->stages[i].skyRotationAngles, sizeof(out.skyRotationAngles));
			}
		}

		zonetool::iw9::clipMap_t converted{};
		converted.name = zonetool::iw9::xhash_named(name);
		converted.mapEnts = asset->mapEnts ? &map_ents : nullptr;
		converted.unknown18 = stages.data();
		converted.unknown20 = static_cast<unsigned char>(stages.size()); // 0x4e71f19
		std::memcpy(converted.broadphaseMin, asset->broadphaseMin, sizeof(vec3_t));
		std::memcpy(converted.broadphaseMax, asset->broadphaseMax, sizeof(vec3_t));
		converted.havokWorldShapeDataSize = static_cast<unsigned int>(havok_data.size());
		converted.havokWorldShapeData = havok_data.empty() ? nullptr : havok_data.data();
		converted.visionSetName = asset->visionSetName;
		converted.unknown2208 = asset->checksum; // TODO: checksum, not proven
		zonetool::iw9::clip_map::dump(&converted);

		add_csv_row("col_map", name);
	}
}
