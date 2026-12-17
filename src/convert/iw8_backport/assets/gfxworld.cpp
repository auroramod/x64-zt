#include <std_include.hpp>
#include "../include.hpp"
#include "gfxworld.hpp"
#include "material.hpp"

namespace zonetool::iw8::converter::backport::gfxworld
{
	namespace
	{
		unsigned int white_color_offset(const GfxWorldTransientZone* zone)
		{
			return (zone->drawVerts.auxDataSize + 15) & ~15u;
		}

		std::unordered_set<std::string> find_ocean_materials()
		{
			std::unordered_set<std::string> names;
			for_each_zone_asset("techsets_"s + filesystem::get_fastfile(), ASSET_TYPE_MATERIAL, [&](void* header)
			{
				const auto* asset = static_cast<const Material*>(header);
				if (material::is_ocean_atlas(asset))
				{
					names.insert(asset->name);
				}
			});
			return names;
		}

		std::unordered_map<unsigned int, white_color_block> find_white_color_blocks(const GfxWorld* world)
		{
			const auto ocean_materials = find_ocean_materials();
			if (ocean_materials.empty())
			{
				return {};
			}

			const auto& surfaces = world->surfaces;
			std::unordered_set<unsigned int> ocean_surf_data;
			std::unordered_set<unsigned int> other_surf_data;
			std::unordered_map<unsigned int, unsigned int> vertex_counts;
			for (auto i = 0u; i < surfaces.count; ++i)
			{
				const auto& surface = surfaces.surfaces[i];
				const auto is_ocean = surface.material && surface.material->name && ocean_materials.contains(surface.material->name);
				(is_ocean ? ocean_surf_data : other_surf_data).insert(surface.surfDataIndex);
				if (is_ocean)
				{
					vertex_counts[surface.surfDataIndex] = std::max(vertex_counts[surface.surfDataIndex], static_cast<unsigned int>(surface.tris.vertexCount));
				}
			}

			std::unordered_map<unsigned int, white_color_block> blocks;
			for (const auto index : ocean_surf_data)
			{
				const auto& data = surfaces.surfData[index];
				if (data.colorOffset)
				{
					continue;
				}
				if (other_surf_data.contains(index))
				{
					ZONETOOL_WARNING("GfxWorld \"%s\": ocean surface data %u is shared with other materials, it keeps no vertex color", world->name, index);
					continue;
				}
				if (data.transientZone >= world->draw.transientZoneCount || !world->draw.transientZones[data.transientZone])
				{
					continue;
				}

				auto& block = blocks[data.transientZone];
				block.vertex_count = std::max(block.vertex_count, vertex_counts[index]);
				block.surf_data.emplace_back(index);
			}
			return blocks;
		}

		const GfxWorld* find_world(const GfxWorldTransientZone* zone)
		{
			const GfxWorld* found = nullptr;
			db_enum_assets(ASSET_TYPE_GFXWORLD, [&](void* header)
			{
				const auto* world = static_cast<const GfxWorld*>(header);
				if (zone->transientZoneIndex < world->draw.transientZoneCount && world->draw.transientZones[zone->transientZoneIndex] == zone)
				{
					found = world;
				}
			});
			return found;
		}
	}

	void dump(GfxWorld* asset)
	{
		const auto blocks = find_white_color_blocks(asset);
		if (blocks.empty())
		{
			zonetool::iw8::gfx_world::dump(asset);
			return;
		}

		std::vector<GfxWorldSurfData> surf_data(asset->surfaces.surfData, asset->surfaces.surfData + asset->surfaces.surfDataCount);
		for (const auto& [zone, block] : blocks)
		{
			const auto offset = white_color_offset(asset->draw.transientZones[zone]);
			for (const auto index : block.surf_data)
			{
				surf_data[index].colorOffset = offset;
			}
			ZONETOOL_INFO("GfxWorld \"%s\": %zu ocean surface data use white vertex color at aux offset 0x%X of transient zone %u", asset->name, block.surf_data.size(), offset, zone);
		}

		auto converted = *asset;
		converted.surfaces.surfData = surf_data.data();
		zonetool::iw8::gfx_world::dump(&converted);
	}

	void dump_transient_zone(GfxWorldTransientZone* asset)
	{
		const auto* world = find_world(asset);
		const auto blocks = world ? find_white_color_blocks(world) : std::unordered_map<unsigned int, white_color_block>{};
		const auto block = blocks.find(asset->transientZoneIndex);
		if (block == blocks.end())
		{
			zonetool::iw8::gfx_world_transient_zone::dump(asset);
			return;
		}

		const auto offset = white_color_offset(asset);
		const auto size = offset + block->second.vertex_count * 4;
		std::vector<char> aux_data(size, 0);
		std::memcpy(aux_data.data(), asset->drawVerts.auxData, asset->drawVerts.auxDataSize);
		std::memset(aux_data.data() + offset, 0xFF, block->second.vertex_count * 4);

		auto converted = *asset;
		converted.drawVerts.auxDataSize = size;
		converted.drawVerts.auxData = aux_data.data();
		ZONETOOL_INFO("GfxWorld transient zone \"%s\": added %u white vertex colors at aux offset 0x%X", asset->name, block->second.vertex_count, offset);
		zonetool::iw8::gfx_world_transient_zone::dump(&converted);
	}
}
