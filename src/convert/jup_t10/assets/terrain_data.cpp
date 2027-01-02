#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_data.hpp"

#include "gfximage.hpp"
#include "terrain_heights.hpp"

#include <formats/archives/xpak.hpp>
#include <jup/xpak.hpp>
#include <utils/io.hpp>

namespace zonetool::jup::converter::t10::terrain_data
{
	namespace target = zonetool::t10;

	namespace
	{
		constexpr auto tile_border = 2;
		constexpr auto root_height_resolution = 1025u;
		constexpr auto stored_tile_resolution = tile_resolution + tile_border * 2;

		template <typename T, typename Sample>
		std::string make_tile(const unsigned int x, const unsigned int y, const Sample& sample)
		{
			std::vector<T> values;
			values.reserve(stored_tile_resolution * stored_tile_resolution);
			for (auto row = -tile_border; row < static_cast<int>(tile_resolution) + tile_border; row++)
			{
				for (auto column = -tile_border; column < static_cast<int>(tile_resolution) + tile_border; column++)
				{
					values.push_back(sample(static_cast<int>(x * tile_resolution) + column, static_cast<int>(y * tile_resolution) + row));
				}
			}
			return {reinterpret_cast<const char*>(values.data()), values.size() * sizeof(T)};
		}

		std::string make_root_height_tile(const grid<unsigned short>& heights)
		{
			const auto step = (heights.width - 1) / (root_height_resolution - 1);
			std::vector<unsigned short> values;
			for (auto y = 0u; y < heights.height(); y += static_cast<unsigned int>(step))
			{
				for (auto x = 0u; x < heights.width; x += static_cast<unsigned int>(step))
				{
					auto total = 0u;
					for (auto i = 0u; i < step * step; i++)
					{
						total += heights.at(x + i % step, y + i / step);
					}
					values.push_back(static_cast<unsigned short>(total / (step * step)));
				}
			}
			std::string data(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(unsigned short));
			data.resize((data.size() + 15) & ~static_cast<std::size_t>(15));
			return data;
		}

		void set_node_height_limits(const grid<unsigned short>& heights, const unsigned int level_count, unsigned short* minimums, unsigned short* maximums)
		{
			const auto finest = level_count - 1;
			for (auto y = 0u; y < 1u << finest; y++)
			{
				for (auto x = 0u; x < 1u << finest; x++)
				{
					auto minimum = heights.at(x * tile_resolution, y * tile_resolution);
					auto maximum = minimum;
					for (auto row = 0u; row < tile_resolution; row++)
					{
						const auto begin = heights.values.begin() + (y * tile_resolution + row) * heights.width + x * tile_resolution;
						const auto [low, high] = std::minmax_element(begin, begin + tile_resolution);
						minimum = std::min(minimum, *low);
						maximum = std::max(maximum, *high);
					}
					const auto index = level_offset(finest) + (y << finest) + x;
					minimums[index] = minimum;
					maximums[index] = maximum;
				}
			}

			for (auto level = finest; level-- > 0;)
			{
				for (auto y = 0u; y < 1u << level; y++)
				{
					for (auto x = 0u; x < 1u << level; x++)
					{
						const auto child = level_offset(level + 1) + (y * 2 << (level + 1)) + x * 2;
						const auto next_row = child + (1u << (level + 1));
						const auto index = level_offset(level) + (y << level) + x;
						minimums[index] = std::min({minimums[child], minimums[child + 1], minimums[next_row], minimums[next_row + 1]});
						maximums[index] = std::max({maximums[child], maximums[child + 1], maximums[next_row], maximums[next_row + 1]});
					}
				}
			}
		}

		target::TerrainTileHeader make_tile_header(const StTerrainSurface& surface, const unsigned int level_count)
		{
			target::TerrainTileHeader header{};
			std::ranges::copy(surface.center, header.center);
			header.halfSize[0] = surface.halfWidth;
			header.halfSize[1] = surface.halfWidth;
			header.resolution[0] = (tile_resolution << (level_count - 1)) + 1;
			header.resolution[1] = header.resolution[0];
			header.tileResolution = tile_resolution;
			header.heightOffset = surface.center[2] + surface.heightOffset;
			header.heightScale = surface.heightScale;
			return header;
		}

		target::TerrainTileInfo make_tile_info(const StTerrainSurface& surface, const unsigned int level_count, const unsigned char type)
		{
			target::TerrainTileInfo info{};
			info.unknown0 = 0xFF;
			info.unknown4 = type;
			info.levelCount = static_cast<unsigned char>(level_count);
			info.size[0] = surface.halfWidth * 2.0f;
			info.size[1] = info.size[0];
			return info;
		}

		struct color_block
		{
			std::array<unsigned short, 2> colors;
			unsigned int indices;
		};

		std::optional<grid<color_block>> read_color_map(const StTerrain* asset, const unsigned short index)
		{
			const auto* image = index < asset->flattenedImagesCount ? asset->flattenedImages[index] : nullptr;
			const auto data = image ? read_image(image) : std::nullopt;
			const auto block_count = image ? static_cast<std::size_t>(image->width / 4) * (image->height / 4) : 0;
			if (!data || image->format != GFX_PF_BC1 || data->size() < block_count * sizeof(color_block))
			{
				return {};
			}

			grid<color_block> result{.width = static_cast<std::size_t>(image->width / 4)};
			result.values.resize(block_count);
			std::memcpy(result.values.data(), data->data(), block_count * sizeof(color_block));
			return result;
		}

		color_block get_texel_block(const grid<color_block>& blocks, const int x, const int y)
		{
			const auto column = std::max(x, 0);
			const auto row = std::max(y, 0);
			const auto& source = blocks.at(column / 4, row / 4);
			const auto index = source.indices >> ((row % 4 * 4 + column % 4) * 2) & 3;
			return {source.colors, index * 0x55555555};
		}

		std::string make_color_tile(const grid<color_block>& colors, const unsigned int x, const unsigned int y, const unsigned int level)
		{
			std::vector<color_block> blocks;
			for (auto row = -tile_border + 2; row < static_cast<int>(tile_resolution) + tile_border; row += 4)
			{
				for (auto column = -tile_border + 2; column < static_cast<int>(tile_resolution) + tile_border; column += 4)
				{
					blocks.push_back(get_texel_block(colors, (static_cast<int>(x * tile_resolution) + column) >> level,
						(static_cast<int>(y * tile_resolution) + row) >> level));
				}
			}
			return {reinterpret_cast<const char*>(blocks.data()), blocks.size() * sizeof(color_block)};
		}

		void convert_cutout(const StTerrain* asset, const unsigned short index, const unsigned int finest, target::VtmData& result, utils::memory::allocator& allocator)
		{
			constexpr auto solid_tile = static_cast<unsigned short>(0xFF);
			constexpr auto empty_tile = static_cast<unsigned short>(0xFE);
			constexpr auto tile_words = tile_resolution * tile_resolution / 32;

			result.cutoutTileResolution = tile_resolution;
			result.unknown4C = tile_resolution + 1;
			result.cutoutTilesPerSide = 1u << finest;
			result.cutoutTileIndexCount = 1u << (finest * 2);
			result.cutoutTileIndices = allocator.allocate_array<unsigned short>(result.cutoutTileIndexCount);
			std::fill_n(result.cutoutTileIndices, result.cutoutTileIndexCount, solid_tile);

			const auto source = read_cutout_map(asset, index);
			if (!source)
			{
				return;
			}

			std::vector<unsigned int> bits;
			for (auto tile = 0u; tile < result.cutoutTileIndexCount; tile++)
			{
				const auto tile_x = tile & ((1u << finest) - 1);
				const auto tile_y = tile >> finest;
				std::vector<unsigned int> words(tile_words);
				for (auto y = 0u; y < tile_resolution; y++)
				{
					for (auto x = 0u; x < tile_resolution; x++)
					{
						const auto column = (tile_x * tile_resolution + x) >> finest;
						const auto row = (tile_y * tile_resolution + y) >> finest;
						words[y / 4 * (tile_resolution / 8) + x / 8] |= static_cast<unsigned int>(is_solid(*source, column, row)) << (y % 4 * 8 + x % 8);
					}
				}

				if (std::ranges::all_of(words, [](const unsigned int word) { return word == 0xFFFFFFFF; }))
				{
					continue;
				}

				if (std::ranges::all_of(words, [](const unsigned int word) { return word == 0; }))
				{
					result.cutoutTileIndices[tile] = empty_tile;
					continue;
				}

				result.cutoutTileIndices[tile] = static_cast<unsigned short>(finest << 8 | result.cutoutTileCount++);
				bits.append_range(words);
			}

			if (result.cutoutTileCount >= empty_tile)
			{
				throw std::runtime_error(std::format("{} terrain cutout tiles, the limit is {}", result.cutoutTileCount, empty_tile - 1));
			}

			result.cutoutBitsCount = static_cast<unsigned int>(bits.size());
			if (!bits.empty())
			{
				result.cutoutBits = allocator.allocate_array<unsigned int>(bits.size());
				std::ranges::copy(bits, result.cutoutBits);
			}
		}
	}

	std::optional<std::string> read_image(const GfxImage* image)
	{
		if (!(image->flags & IMG_FLAG_STREAMED))
		{
			return image->pixels.residentData ? std::optional<std::string>(std::in_place, image->pixels.residentData, image->totalSize) : std::nullopt;
		}

		const auto part_count = image->streamedPartCount & 0xF;
		return image->streams && part_count ? zonetool::jup::xpak::read(image->streams[part_count - 1].key) : std::nullopt;
	}

	std::uint64_t write_stream(const std::string& data)
	{
		const auto key = zonetool::xpak::make_key(data);
		const auto path = filesystem::get_dump_path() + zonetool::xpak::get_entry_name(key);
		if (!utils::io::write_file(path, data))
		{
			throw std::runtime_error(std::format("cannot write \"{}\"", path));
		}
		return key;
	}

	void set_resident_data(target::DataBlob& blob, const std::string& data, utils::memory::allocator& allocator)
	{
		blob.size = static_cast<unsigned int>(data.size());
		blob.flags = target::DATA_BLOB_RESIDENT;
		blob.data = allocator.allocate_array<unsigned char>(data.size());
		std::memcpy(blob.data, data.data(), data.size());
	}

	void set_streamed_data(target::DataBlob& blob, const std::string& data)
	{
		const auto key = write_stream(data);
		blob.size = static_cast<unsigned int>(key);
		blob.flags = static_cast<target::DataBlobFlags>(key >> 32);
	}

	target::DataBlob* make_texture_blob(const std::string& data, const unsigned int resolution, const target::GfxPixelFormat format, const bool resident,
		utils::memory::allocator& allocator)
	{
		auto* blob = allocator.allocate<target::DataBlob>();
		blob->pages = allocator.allocate<target::DataBlobPage>();
		blob->pages->size = static_cast<unsigned int>(data.size());
		blob->pages->width = static_cast<unsigned short>(resolution);
		blob->pages->height = static_cast<unsigned short>(resolution);
		blob->pages->depth = 1;
		blob->pages->levelCount = 1;
		blob->pages->format = static_cast<unsigned char>(format);
		blob->layout = static_cast<target::DataBlobLayout>(0x289);
		if (resident)
		{
			set_resident_data(*blob, data, allocator);
		}
		else
		{
			set_streamed_data(*blob, data);
		}
		return blob;
	}

	std::optional<grid<unsigned char>> read_layer_map(const StTerrain* asset, const unsigned short index)
	{
		const auto* image = index < asset->flattenedImagesCount ? asset->flattenedImages[index] : nullptr;
		const auto data = image ? read_image(image) : std::nullopt;
		if (!data || image->format != GFX_PF_R8_UINT || data->size() < static_cast<std::size_t>(image->width) * image->height)
		{
			return {};
		}

		grid<unsigned char> result{.width = image->width};
		result.values.assign(data->begin(), data->begin() + static_cast<std::size_t>(image->width) * image->height);
		return result;
	}

	std::optional<grid<unsigned int>> read_cutout_map(const StTerrain* asset, const unsigned short index)
	{
		const auto* image = index < asset->flattenedImagesCount ? asset->flattenedImages[index] : nullptr;
		const auto data = image ? read_image(image) : std::nullopt;
		if (!data || image->format != GFX_PF_R32_UINT || data->size() < static_cast<std::size_t>(image->width) * image->height * sizeof(unsigned int))
		{
			return {};
		}

		grid<unsigned int> result{.width = image->width};
		result.values.resize(static_cast<std::size_t>(image->width) * image->height);
		std::memcpy(result.values.data(), data->data(), result.values.size() * sizeof(unsigned int));
		return result;
	}

	std::array<float, 2> distortion::sample(const float x, const float y) const
	{
		const auto width = static_cast<std::ptrdiff_t>(this->offsets.width);
		const auto height = static_cast<std::ptrdiff_t>(this->offsets.height());
		const auto column = x * this->scale * width - 0.5f;
		const auto row = y * this->scale * height - 0.5f;
		const auto left = static_cast<std::ptrdiff_t>(std::floor(column));
		const auto top = static_cast<std::ptrdiff_t>(std::floor(row));
		const auto read = [&](const std::ptrdiff_t texel_x, const std::ptrdiff_t texel_y, const unsigned int axis)
		{
			return this->offsets.at((texel_x % width + width) % width, (texel_y % height + height) % height)[axis];
		};

		std::array<float, 2> result{};
		for (auto axis = 0u; axis < result.size(); axis++)
		{
			result[axis] = std::lerp(std::lerp(read(left, top, axis), read(left + 1, top, axis), column - left),
				std::lerp(read(left, top + 1, axis), read(left + 1, top + 1, axis), column - left), row - top);
		}
		return result;
	}

	distortion read_distortion(const StTerrain* asset)
	{
		distortion result{.scale = asset->distortScale, .amplitude = asset->distortAmplitude};
		if (result.amplitude <= 0.0f)
		{
			return {};
		}

		const auto read_offsets = [&](const GfxImage* image)
		{
			const auto decoded = gfximage::decode_mask(image, std::numeric_limits<std::size_t>::max());
			if (!decoded)
			{
				return;
			}

			const auto& pixels = *decoded->GetImages();
			result.offsets.width = pixels.width;
			for (std::size_t y = 0; y < pixels.height; y++)
			{
				for (std::size_t x = 0; x < pixels.width; x++)
				{
					const auto* color = pixels.pixels + y * pixels.rowPitch + x * 4;
					result.offsets.values.push_back({color[0] / 127.5f - 1.0f, color[1] / 127.5f - 1.0f});
				}
			}
		};

		if (asset->distortMap)
		{
			read_offsets(asset->distortMap);
		}
		else if (const auto path = game_files::find_zone("code_post_gfx"))
		{
			auto db = db_create();
			db_scope scope(*db);
			const auto zone = zonetool::jup::load_zone(*path);
			const auto image = std::ranges::find_if(zone->assets, [](const auto& loaded)
			{
				return !loaded.referenced && loaded.type == ASSET_TYPE_IMAGE
					&& bare_hash(static_cast<const GfxImage*>(loaded.header)->name.value) == 0x135AF263328D3199; // default distort map (0x7FF747E1706E)
			});
			if (image != zone->assets.end())
			{
				read_offsets(static_cast<const GfxImage*>(image->header));
			}
		}

		if (result.offsets.values.empty())
		{
			ZONETOOL_WARNING("stterrain \"%016llX\": the distort map is not on disk, the layer edges are straight", asset->name.value);
			return {};
		}
		return result;
	}

	bool is_solid(const grid<unsigned int>& cutout, const std::ptrdiff_t x, const std::ptrdiff_t y)
	{
		return cutout.at(x / 8, y / 4) >> (y % 4 * 8 + x % 8) & 1;
	}

	grid<unsigned short> read_height_map(const StTerrain* asset, const StTerrainSurface& surface)
	{
		const auto* image = surface.heightImageIndex < asset->flattenedImagesCount ? asset->flattenedImages[surface.heightImageIndex] : nullptr;
		if (image && image->width == 1 && image->height == 1)
		{
			return terrain_heights::read(asset, surface);
		}

		const auto data = image ? read_image(image) : std::nullopt;
		const auto cell_count = static_cast<unsigned int>(std::lround(surface.halfWidth * 2.0f / surface.texelSize));
		if (!data || image->format != GFX_PF_R16 || image->width <= cell_count || image->height <= cell_count
			|| data->size() < static_cast<std::size_t>(image->width) * image->height * sizeof(unsigned short))
		{
			throw std::runtime_error("the terrain height map is not on disk");
		}

		grid<unsigned short> result{.width = cell_count + 1};
		for (auto y = 0u; y <= cell_count; y++)
		{
			const auto* row = reinterpret_cast<const unsigned short*>(data->data()) + static_cast<std::size_t>(y) * image->width;
			result.values.insert(result.values.end(), row, row + result.width);
		}
		return result;
	}

	grid<unsigned short> resize_height_map(const grid<unsigned short>& source, const unsigned int cell_count)
	{
		grid<unsigned short> result{.width = cell_count + 1};
		result.values.reserve(result.width * result.width);
		const auto scale = static_cast<double>(source.width - 1) / cell_count;
		for (auto y = 0u; y <= cell_count; y++)
		{
			const auto row = static_cast<int>(y * scale);
			const auto row_weight = y * scale - row;
			for (auto x = 0u; x <= cell_count; x++)
			{
				const auto column = static_cast<int>(x * scale);
				const auto column_weight = x * scale - column;
				const auto top = std::lerp(static_cast<double>(source.at(column, row)), static_cast<double>(source.at(column + 1, row)), column_weight);
				const auto bottom = std::lerp(static_cast<double>(source.at(column, row + 1)), static_cast<double>(source.at(column + 1, row + 1)), column_weight);
				result.values.push_back(static_cast<unsigned short>(std::lround(std::lerp(top, bottom, row_weight))));
			}
		}
		return result;
	}

	void dump_height_tiles(const StTerrain* asset, const StTerrainSurface& surface, const grid<unsigned short>& heights, const unsigned int level_count)
	{
		utils::memory::allocator allocator;
		target::VHMData result{};
		result.name.value = asset->name.value;
		result.header = make_tile_header(surface, level_count);
		result.tileCount = 1;
		result.tiles = allocator.allocate<target::VHMTile>();

		auto& tile = *result.tiles;
		tile.info = make_tile_info(surface, level_count, 2);
		tile.blobCount = level_offset(level_count);
		tile.blobs = allocator.allocate_array<target::DataBlob*>(tile.blobCount);
		tile.unknown20 = make_texture_blob(make_root_height_tile(heights), root_height_resolution, target::GFX_PF_R16, true, allocator);

		const auto finest = level_count - 1;
		std::fill_n(tile.blobs, level_offset(finest), tile.unknown20);
		for (auto y = 0u; y < 1u << finest; y++)
		{
			for (auto x = 0u; x < 1u << finest; x++)
			{
				const auto data = make_tile<unsigned short>(x, y, [&](const int column, const int row) { return heights.at(column, row); });
				tile.blobs[level_offset(finest) + (y << finest) + x] = make_texture_blob(data, stored_tile_resolution, target::GFX_PF_R16, false, allocator);
			}
		}

		tile.minHeights = allocator.allocate_array<unsigned short>(tile.blobCount);
		tile.maxHeights = allocator.allocate_array<unsigned short>(tile.blobCount);
		set_node_height_limits(heights, level_count, tile.minHeights, tile.maxHeights);

		target::vhm_data::dump(&result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VHMDATA), target::get_asset_name(target::ASSET_TYPE_VHMDATA, &result));
	}

	void dump_layer_tiles(const StTerrain* asset, const StTerrainSurface& surface, const unsigned int level_count)
	{
		const auto layers = read_layer_map(asset, surface.layerImageIndex);
		const auto colors = read_color_map(asset, surface.colorImageIndex);
		if (!layers || !colors)
		{
			ZONETOOL_WARNING("stterrain \"%016llX\": the layer map or the color map is not on disk, vtmdata is not converted", asset->name.value);
			return;
		}

		utils::memory::allocator allocator;
		const auto finest = level_count - 1;
		target::VtmData result{};
		result.name.value = asset->name.value;
		result.header.tiles = make_tile_header(surface, level_count);
		result.header.unknown2C = 1;
		result.unknown38 = 2;
		result.tileCount = 1;
		result.tiles = allocator.allocate<target::VtmDataTile>();

		auto& tile = *result.tiles;
		tile.info = make_tile_info(surface, level_count, 1);
		tile.pairCount = level_offset(level_count);
		tile.pairs = allocator.allocate_array<target::VtmDataBlobPair>(tile.pairCount);
		for (auto level = 0u; level < level_count; level++)
		{
			for (auto y = 0u; y < 1u << level; y++)
			{
				for (auto x = 0u; x < 1u << level; x++)
				{
					const auto layer_data = make_tile<unsigned char>(x, y, [&](const int column, const int row) { return layers->at(column >> level, row >> level); });
					auto& pair = tile.pairs[level_offset(level) + (y << level) + x];
					pair.unknown0 = make_texture_blob(make_color_tile(*colors, x, y, level), stored_tile_resolution, target::GFX_PF_BC1, level == 0, allocator);
					pair.unknown8 = make_texture_blob(layer_data, stored_tile_resolution, target::GFX_PF_R8, level == 0, allocator);
				}
			}
		}

		convert_cutout(asset, surface.cutoutImageIndex, finest, result, allocator);
		target::vtm_data::dump(&result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VTMDATA), target::get_asset_name(target::ASSET_TYPE_VTMDATA, &result));
	}
}
