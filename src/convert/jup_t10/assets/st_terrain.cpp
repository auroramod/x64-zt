#include <std_include.hpp>

#include "../include.hpp"
#include "st_terrain.hpp"
#include "terrain_data.hpp"
#include "terrain_surfaces.hpp"

#include <jup/xpak.hpp>

namespace zonetool::jup::converter::t10::st_terrain
{
	namespace target = zonetool::t10;

	namespace
	{
		template <typename T, typename S>
		T* copy_records(const S* source, const std::size_t count, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(T) == sizeof(S));
			if (!source || !count)
			{
				return nullptr;
			}
			auto* result = allocator.allocate_array<T>(count);
			std::memcpy(result, source, count * sizeof(T));
			return result;
		}

		target::Bounds convert_bounds(const Bounds& source)
		{
			target::Bounds result{};
			std::ranges::copy(source.midPoint, result.midPoint);
			std::ranges::copy(source.halfSize, result.halfSize);
			return result;
		}

		void convert_layer(const StTerrainLayerMaterial& source, target::StTerrainLayerMaterial& result, utils::memory::allocator& allocator)
		{
			result.material = source.material ? name_reference<target::Material>(source.material->name.value, allocator) : nullptr;
			std::ranges::copy(source.stFromXYZ, result.unknown10.stFromXYZ);
			result.unknown10.himipInvSqRadius = source.himipInvSqRadius;
			result.unknown10.layerIndex = source.layerIndex;
			result.unknown38 = static_cast<unsigned char>(source.unknown48);
			std::ranges::copy(source.textureTransform, result.unknown3C.transform);

			auto flags = static_cast<unsigned int>(target::ST_TERRAIN_LAYER_UNKNOWN1);
			flags |= source.flags & ST_TERRAIN_LAYER_IMAGE2 ? target::ST_TERRAIN_LAYER_IMAGE2 : 0;
			flags |= source.flags & ST_TERRAIN_LAYER_IMAGE4 ? target::ST_TERRAIN_LAYER_IMAGE4 : 0;
			result.flags = static_cast<target::StTerrainLayerFlags>(flags);

			std::ranges::copy(source.uvScale, result.uvScale);
			std::ranges::copy(source.unknown90, result.unknown6C);
			std::ranges::copy(source.unknownF0, result.unknownD0);
			std::ranges::copy(source.unknown114, result.unknownD0 + 2);
		}

		void convert_layers(const StTerrainSurface& source, target::StTerrainSurface& result, utils::memory::allocator& allocator)
		{
			std::unordered_map<const unsigned short*, unsigned short*> image_indices;
			result.layerMaterialCount = source.layerMaterialsCount;
			result.layerMaterials = allocator.allocate_array<target::StTerrainLayerMaterial>(source.layerMaterialsCount);
			for (auto i = 0u; i < source.layerMaterialsCount; i++)
			{
				const auto& layer = source.layerMaterials[i];
				convert_layer(layer, result.layerMaterials[i], allocator);
				if (layer.imageIndices)
				{
					auto& indices = image_indices[layer.imageIndices];
					indices = indices ? indices : copy_records<unsigned short>(layer.imageIndices, 8, allocator);
					result.layerMaterials[i].imageIndices = indices;
				}
			}
		}

		void convert_clutter_buffer(const CompressedBuffer& source, target::DataBlob& result, utils::memory::allocator& allocator)
		{
			const auto key = source.size | static_cast<std::uint64_t>(source.flags) << 32;
			const auto is_resident = (source.flags >> 31) != 0;
			const auto data = is_resident ? std::optional<std::string>(std::in_place, source.data, source.size) : zonetool::jup::xpak::read(key);
			if (!data)
			{
				throw std::runtime_error(std::format("terrain clutter buffer {:016X} is not on disk", key));
			}

			const auto page_count = source.blockInfo >> 7;
			const auto* pages = reinterpret_cast<const CompressedBufferPage*>(source.blocks);
			result.layout = static_cast<target::DataBlobLayout>(page_count << 9 | 9);
			result.bufferPages = allocator.allocate_array<target::GfxDataBlobPage>(page_count);
			for (auto i = 0u; i < page_count; i++)
			{
				result.bufferPages[i] = {0x8000802, pages[i].offset, pages[i].stride, pages[i].count};
			}

			if (is_resident)
			{
				terrain_data::set_resident_data(result, *data, allocator);
			}
			else
			{
				terrain_data::set_streamed_data(result, *data);
			}
		}

		void convert_clutter(const StTerrainSurface& source, target::StTerrainSurface& result, utils::memory::allocator& allocator)
		{
			result.clutterLayerCount = source.clutterLayerCount;
			result.clutterLayers = allocator.allocate_array<target::StTerrainSurfaceClutterLayer>(source.clutterLayerCount);
			for (auto i = 0u; i < source.clutterLayerCount; i++)
			{
				const auto& from = source.clutterLayers[i];
				auto& to = result.clutterLayers[i];
				std::ranges::copy(from.unknown0, to.unknown0);
				std::ranges::copy(from.center, to.center);
				to.center[2] -= source.center[2];
				to.unknown58 = from.unknown30.unknown28;
				to.unknown60Count = from.unknown30.unknown30Count;
				to.unknown60 = copy_records<unsigned short>(from.unknown30.unknown30, to.unknown60Count, allocator);
				to.unknown68 = from.unknown68;
				convert_clutter_buffer(from.unknown30.buffer, to.blob, allocator);

				to.entryCount = from.entryCount;
				to.entries = allocator.allocate_array<target::StTerrainClutterLayer9>(from.entryCount);
				for (auto j = 0u; j < from.entryCount; j++)
				{
					const auto& entry = from.entries[j];
					std::ranges::copy(entry.unknown0, to.entries[j].unknown0);
					std::ranges::copy(entry.unknown70, to.entries[j].unknown68);
					to.entries[j].unknown70 = entry.unknown6C;
				}
			}
		}

		void set_node_heights(const terrain_data::grid<unsigned short>& heights, const unsigned int level_count, target::StTerrainSurface& result,
			utils::memory::allocator& allocator)
		{
			result.heightLevelCount = level_count;
			result.unknown160Count = terrain_data::level_offset(level_count);
			result.unknown160 = allocator.allocate_array<unsigned short>(result.unknown160Count);
			result.unknown168 = allocator.allocate_array<unsigned short>(result.unknown160Count);
			for (auto level = 0u; level < level_count; level++)
			{
				const auto width = (heights.width - 1) >> level;
				for (auto i = 0u; i < 1u << (level * 2); i++)
				{
					const auto left = (i & ((1u << level) - 1)) * width;
					const auto top = (i >> level) * width;
					unsigned short minimum = 0xFFFF;
					unsigned short maximum = 0;
					for (auto y = top; y <= top + width; y++)
					{
						const auto row = heights.values.begin() + y * heights.width + left;
						const auto [low, high] = std::minmax_element(row, row + width + 1);
						minimum = std::min(minimum, *low);
						maximum = std::max(maximum, *high);
					}
					result.unknown160[terrain_data::level_offset(level) + i] = maximum;
					result.unknown168[terrain_data::level_offset(level) + i] = minimum;
				}
			}
		}

		void set_layer_sets(const StTerrainSurface& source, const unsigned int level_count, target::StTerrainSurface& result, utils::memory::allocator& allocator)
		{
			result.layerSetLevelCount = level_count;
			result.unknown150Count = terrain_data::level_offset(level_count);
			result.unknown150 = allocator.allocate_array<unsigned short>(result.unknown150Count);
			for (auto level = 0u; level < level_count; level++)
			{
				const auto& cells = source.cellGrid.cells[level_count - 1 - level];
				std::transform(cells.entries, cells.entries + cells.xCount * cells.yCount, result.unknown150 + terrain_data::level_offset(level),
					[](const StTerrainCellEntry& cell) { return cell.layerSetIndex; });
			}
		}

		void convert_surface(const StTerrainSurface& source, const terrain_data::grid<unsigned short>& heights, target::StTerrainSurface& result,
			utils::memory::allocator& allocator)
		{
			const auto level_count = source.cellGrid.cellCount;
			terrain_data::convert_nodes(source, result, allocator);
			convert_layers(source, result, allocator);
			convert_clutter(source, result, allocator);
			set_layer_sets(source, level_count, result, allocator);
			set_node_heights(heights, level_count, result, allocator);

			auto& info = result.unknown68;
			info.levelCount = level_count;
			info.center[0] = source.center[0];
			info.center[1] = source.center[1];
			std::ranges::transform(source.bounds, info.bounds, convert_bounds);
			info.layerCount = source.layerCount;
			info.unknown44 = source.unknown9C;
			std::ranges::copy(source.origin, info.origin);
			std::ranges::fill(info.resolution, static_cast<unsigned int>(heights.width));
			std::ranges::fill(info.texelSize, source.halfWidth * 2.0f / static_cast<float>(heights.width - 1));
			info.halfWidth = source.halfWidth;

			result.unknown178BitCount = terrain_data::level_offset(4);
			result.unknown178 = allocator.allocate_array<unsigned int>((result.unknown178BitCount * 2 + 31) >> 5);
		}

		target::StTerrainHeader make_header(const StTerrain* asset, const StTerrainSurface& surface, const target::StTerrainSurfaceInfo& info)
		{
			target::StTerrainHeader header{};
			std::ranges::fill(header.unknown0, 0xFFFFFFFF);
			std::ranges::copy(info.resolution, header.resolution);
			std::ranges::fill(header.texelSize, info.texelSize[0]);
			header.heightOffset = surface.center[2] + surface.heightOffset;
			header.heightScale = surface.heightScale;
			for (auto axis = 0; axis < 2; axis++)
			{
				header.size[axis] = surface.halfWidth * 2.0f;
				header.negativeCenter[axis] = -surface.center[axis];
			}
			header.unknown50[0] = asset->distortScale;
			header.unknown50[1] = asset->distortAmplitude;
			return header;
		}

		void convert(const StTerrain* asset, target::StTerrain& result, utils::memory::allocator& allocator)
		{
			const auto& surface = asset->surfaces[0];
			const auto level_count = surface.cellGrid.cellCount;
			const auto heights = terrain_data::resize_height_map(terrain_data::read_height_map(asset, surface), terrain_data::tile_resolution << (level_count - 1));

			result.name.value = asset->name.value;
			result.hasSurface = true;
			convert_surface(surface, heights, result.surface, allocator);

			result.imageGroupCount = asset->imageGroupCount;
			result.imageGroups = allocator.allocate_array<target::StTerrainImageGroup>(asset->imageGroupCount);
			for (auto i = 0u; i < asset->imageGroupCount; i++)
			{
				terrain_data::convert_image_group(asset->imageGroups[i], result.imageGroups[i], allocator);
			}

			result.unknown1F0 = 1;
			result.unknown208Count = asset->unknown60Count;
			result.unknown208 = copy_records<target::StTerrainUnknownB0>(asset->unknown60, asset->unknown60Count, allocator);
			result.unknown210 = asset->unknown80;
			std::ranges::transform(asset->unknown84, result.unknown214, convert_bounds);

			result.flattenedImagesCount = asset->flattenedImagesCount;
			result.flattenedImages = allocator.allocate_array<target::GfxImage*>(asset->flattenedImagesCount);
			for (auto i = 0u; i < asset->flattenedImagesCount; i++)
			{
				const auto* image = asset->flattenedImages[i];
				result.flattenedImages[i] = image ? name_reference<target::GfxImage>(image->name.value, allocator) : nullptr;
			}

			result.clutterSamplePoints.sampleCount = asset->clutterSamplePoints.sampleCount;
			result.clutterSamplePoints.samplePoints = copy_records<vec2_t>(asset->clutterSamplePoints.samplePoints, asset->clutterSamplePoints.sampleCount, allocator);
			result.unknown270Count = asset->unknownF0Count;
			result.unknown270 = copy_records<target::StTerrainUnknownB0>(asset->unknownF0, asset->unknownF0Count, allocator);
			result.unknown278 = make_header(asset, surface, result.surface.unknown68);
			result.minHeight = asset->minHeight;
			result.maxHeight = asset->maxHeight;
			result.unknown2E8 = 1;
			result.unknown2E9[0] = 1;
			result.unknown2E9[1] = 1;
			result.unknown2F8[0] = 32.0f;
			result.unknown2F8[1] = 2048.0f;

			terrain_data::dump_height_tiles(asset, surface, heights, level_count);
			terrain_data::dump_layer_tiles(asset, surface, level_count);
		}
	}

	bool is_supported(const StTerrain* asset)
	{
		return asset->surfaceCount == 1 && asset->surfaces[0].bufferCount && asset->surfaces[0].cellGrid.cellCount && !asset->materials.materialCount;
	}

	void dump(StTerrain* asset)
	{
		if (!is_supported(asset))
		{
			if (const auto terrain = terrain_surfaces::build())
			{
				terrain_surfaces::dump_materials(*terrain);
			}

			ZONETOOL_WARNING("stterrain \"%016llX\": %u decal materials and the clutter are not converted", asset->name.value, asset->materials.materialCount);
			return;
		}

		utils::memory::allocator allocator;
		target::StTerrain converted{};
		convert(asset, converted, allocator);
		target::st_terrain::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_ST_TERRAIN), target::get_asset_name(target::ASSET_TYPE_ST_TERRAIN, &converted));
	}
}
