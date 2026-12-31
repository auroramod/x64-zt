#include <std_include.hpp>

#include "../include.hpp"
#include "lightmap.hpp"
#include "gfxworld.hpp"

#include <iw8/xpak.hpp>

#include <formats/images/image_compress.hpp>

#include <DirectXPackedVector.h>

#include <map>
#include <numeric>

namespace zonetool::iw8::converter::iw9::lightmap
{
	namespace
	{
		namespace target = zonetool::iw9;

		enum lightmap_limits : unsigned int
		{
			max_page_size = 4096, // atlas packer (0x2eba541)
			max_page_count = 8, // atlas packer (0x2eba3cb)
			no_lightmap = 0x1FE,
		};

		struct source_images
		{
			const GfxImage* primary{};
			const GfxImage* secondary{};
			const GfxImage* normal{};
		};

		using coordinate = std::array<float, 2>;

		const GfxImage* find_image(const char* name)
		{
			return static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, name));
		}

		std::optional<source_images> find_source_images()
		{
			const source_images images{find_image("iw7_lightmap_primary"), find_image("iw7_lightmap_secondary"), find_image("iw7_lightmap_normal")};
			if (!images.primary || !images.secondary || !images.normal)
			{
				return {};
			}

			if (images.secondary->format != GFX_PF_BC6H || images.normal->format != GFX_PF_R8G8 || images.secondary->width != images.normal->width
				|| images.secondary->height != images.normal->height * 2 || images.secondary->numElements != images.normal->numElements)
			{
				ZONETOOL_WARNING("the native lightmap images have an unknown layout, the small lightmap is used");
				return {};
			}

			return images;
		}

		unsigned int find_root(std::vector<unsigned int>& parents, unsigned int index)
		{
			while (parents[index] != index)
			{
				parents[index] = parents[parents[index]];
				index = parents[index];
			}

			return index;
		}

		surface_charts find_charts(const std::vector<coordinate>& coordinates, const std::span<const unsigned short> indices,
			const unsigned int lightmap, const unsigned int width, const unsigned int height)
		{
			std::vector<unsigned int> parents(coordinates.size());
			std::map<coordinate, unsigned int> welded;
			for (auto i = 0u; i < coordinates.size(); i++)
			{
				parents[i] = welded.try_emplace(coordinates[i], i).first->second;
			}

			for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
			{
				const auto root = find_root(parents, indices[i]);
				parents[find_root(parents, indices[i + 1])] = root;
				parents[find_root(parents, indices[i + 2])] = root;
			}

			std::map<unsigned int, std::pair<coordinate, coordinate>> bounds;
			for (auto i = 0u; i < coordinates.size(); i++)
			{
				const auto& value = coordinates[i];
				auto& [mins, maxs] = bounds.try_emplace(find_root(parents, i), value, value).first->second;
				for (auto axis = 0; axis < 2; axis++)
				{
					mins[axis] = std::min(mins[axis], value[axis]);
					maxs[axis] = std::max(maxs[axis], value[axis]);
				}
			}

			surface_charts result;
			std::map<unsigned int, unsigned int> root_rects;
			const auto first_texel = [](const float value, const unsigned int size)
			{
				return static_cast<unsigned int>(std::clamp(std::floor(value * size - 0.5f), 0.0f, size - 1.0f));
			};
			for (const auto& [root, value] : bounds)
			{
				const auto& [mins, maxs] = value;
				const auto x = first_texel(mins[0], width);
				const auto y = first_texel(mins[1], height);
				const auto last_x = std::min(first_texel(maxs[0], width) + 1, width - 1);
				const auto last_y = std::min(first_texel(maxs[1], height) + 1, height - 1);
				root_rects[root] = static_cast<unsigned int>(result.rects.size());
				result.rects.emplace_back(lightmap, x, y, last_x - x + 1, last_y - y + 1);
			}

			for (auto i = 0u; i < coordinates.size(); i++)
			{
				result.vertex_rects.emplace_back(root_rects[find_root(parents, i)]);
			}

			return result;
		}

		std::size_t get_area(const rect& value)
		{
			return static_cast<std::size_t>(value.width) * value.height;
		}

		bool place_rects(std::map<rect, placement>& page, const unsigned int page_size)
		{
			std::vector<placement*> order;
			for (auto& [source, value] : page)
			{
				order.emplace_back(&value);
			}

			std::ranges::stable_sort(order, [](const auto* a, const auto* b)
			{
				return a->source.height > b->source.height;
			});

			auto x = 0u, y = 0u, row_height = 0u;
			for (auto* value : order)
			{
				if (x + value->source.width > page_size)
				{
					y += row_height;
					x = row_height = 0;
				}

				if (y + value->source.height > page_size)
				{
					return false;
				}

				value->x = x;
				value->y = y;
				x += value->source.width;
				row_height = std::max(row_height, value->source.height);
			}

			return true;
		}

		std::optional<std::vector<std::map<rect, placement>>> pack_pages(const std::vector<surface_charts>& charts, const unsigned int page_size,
			const unsigned int page_count, std::vector<unsigned short>& surface_pages)
		{
			std::size_t area = 0;
			std::set<rect> unique_rects;
			for (const auto& surface : charts)
			{
				for (const auto& value : surface.rects)
				{
					area += unique_rects.emplace(value).second ? get_area(value) : 0;
				}
			}

			std::vector<std::map<rect, placement>> pages(page_count);
			auto page = 0u;
			std::size_t used = 0;
			for (auto i = 0u; i < charts.size(); i++)
			{
				if (charts[i].rects.empty())
				{
					continue;
				}

				if (used > area / page_count && page + 1 < page_count)
				{
					page++;
					used = 0;
				}

				surface_pages[i] = static_cast<unsigned short>(page);
				for (const auto& value : charts[i].rects)
				{
					used += pages[page].try_emplace(value, placement{value, page, 0, 0}).second ? get_area(value) : 0;
				}
			}

			const auto placed = std::ranges::all_of(pages, [&](auto& value) { return place_rects(value, page_size); });
			return placed ? std::make_optional(std::move(pages)) : std::nullopt;
		}

		std::optional<DirectX::ScratchImage> decode_light(const std::string& pixels, const unsigned int width, const unsigned int height,
			const std::size_t slice)
		{
			DirectX::Image source{};
			source.format = DXGI_FORMAT_BC6H_UF16;
			source.width = width;
			source.height = height;
			if (FAILED(DirectX::ComputePitch(source.format, width, height, source.rowPitch, source.slicePitch))
				|| source.slicePitch * (slice + 1) > pixels.size())
			{
				return {};
			}

			source.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data())) + source.slicePitch * slice;

			DirectX::ScratchImage result;
			if (FAILED(DirectX::Decompress(source, DXGI_FORMAT_R16G16B16A16_FLOAT, result)))
			{
				return {};
			}

			return result;
		}

		float get_direction_z(const std::uint8_t* texel)
		{
			const auto u = texel[0] / 255.0f * 2.0f - 1.0f;
			const auto v = texel[1] / 255.0f * 2.0f - 1.0f;
			const auto x = (u + v) * 0.5f;
			const auto y = (u - v) * 0.5f;
			const auto z = 1.0f - std::abs(x) - std::abs(y);
			return std::max(z / std::sqrt(x * x + y * y + z * z), 0.001f);
		}

		struct page_images
		{
			DirectX::ScratchImage ambient;
			DirectX::ScratchImage light;
			DirectX::ScratchImage direction;
		};

		std::optional<page_images> make_page(const unsigned int size)
		{
			page_images page;
			if (FAILED(page.ambient.Initialize2D(DXGI_FORMAT_R8_UNORM, size, size, 1, 1))
				|| FAILED(page.light.Initialize2D(DXGI_FORMAT_R16G16B16A16_FLOAT, size, size, 1, 1))
				|| FAILED(page.direction.Initialize2D(DXGI_FORMAT_R8G8_UNORM, size, size, 1, 1)))
			{
				return {};
			}

			std::memset(page.ambient.GetPixels(), 0xFF, page.ambient.GetPixelsSize());
			std::memset(page.light.GetPixels(), 0, page.light.GetPixelsSize());
			std::memset(page.direction.GetPixels(), 0x80, page.direction.GetPixelsSize());
			return page;
		}

		void copy_rect(const placement& value, const DirectX::Image& top, const DirectX::Image& bottom, const std::uint8_t* directions,
			const std::size_t source_width, const page_images& page)
		{
			const auto& ambient = *page.ambient.GetImage(0, 0, 0);
			const auto& light = *page.light.GetImage(0, 0, 0);
			const auto& direction = *page.direction.GetImage(0, 0, 0);
			for (auto row = 0u; row < value.source.height; row++)
			{
				const auto source_row = value.source.y + row;
				const auto target_row = value.y + row;
				for (auto column = 0u; column < value.source.width; column++)
				{
					const auto source_column = value.source.x + column;
					const auto target_column = value.x + column;
					const auto* top_texel = reinterpret_cast<const std::uint16_t*>(top.pixels + source_row * top.rowPitch) + source_column * 4;
					const auto* bottom_texel = reinterpret_cast<const std::uint16_t*>(bottom.pixels + source_row * bottom.rowPitch) + source_column * 4;
					const auto* direction_texel = directions + (source_row * source_width + source_column) * 2;
					std::memcpy(direction.pixels + target_row * direction.rowPitch + target_column * 2, direction_texel, 2);

					auto* light_texel = reinterpret_cast<std::uint16_t*>(light.pixels + target_row * light.rowPitch) + target_column * 4;
					const auto direction_z = get_direction_z(direction_texel);
					auto top_sum = 0.0f;
					auto light_sum = 0.0f;
					for (auto channel = 0; channel < 3; channel++)
					{
						const auto top_value = DirectX::PackedVector::XMConvertHalfToFloat(top_texel[channel]);
						const auto light_value = top_value + DirectX::PackedVector::XMConvertHalfToFloat(bottom_texel[channel]) * direction_z;
						light_texel[channel] = DirectX::PackedVector::XMConvertFloatToHalf(light_value);
						top_sum += top_value;
						light_sum += light_value;
					}

					const auto ambient_value = light_sum > 0.0f ? top_sum / light_sum : 1.0f;
					ambient.pixels[target_row * ambient.rowPitch + target_column] = static_cast<std::uint8_t>(std::clamp(ambient_value, 0.0f, 1.0f) * 255.0f + 0.5f);
				}
			}
		}

		bool write_texture(const DirectX::ScratchImage& source, const DXGI_FORMAT format, const target::GfxPixelFormat target_format,
			target::GfxImageRaw& result, utils::memory::allocator& allocator)
		{
			const auto compressed = image_compress::compress(source, format, DirectX::TEX_COMPRESS_DEFAULT);
			if (!compressed)
			{
				return false;
			}

			const auto& metadata = compressed->GetMetadata();
			result.desc.format = target_format;
			result.desc.flags = static_cast<target::GfxImageFlags>(target::IMG_FLAG_MAPTYPE_2D | target::IMG_FLAG_NOMIPMAPS | target::IMG_FLAG_NOPICMIP);
			result.desc.totalSize = static_cast<unsigned int>(compressed->GetPixelsSize());
			result.desc.width = static_cast<unsigned short>(metadata.width);
			result.desc.height = static_cast<unsigned short>(metadata.height);
			result.desc.depth = 1;
			result.desc.numElements = 1;
			result.desc.levelCount = 1;
			result.pixels = allocator.allocate_array<char>(result.desc.totalSize);
			std::memcpy(result.pixels, compressed->GetPixels(), result.desc.totalSize);
			return true;
		}
	}

	atlas repack(const GfxWorld* world, gfxworld::zone_geometry& geometry)
	{
		const auto images = find_source_images();
		if (!images)
		{
			return {};
		}

		const auto width = images->normal->width;
		const auto height = images->normal->height;
		const auto& surfaces = world->surfaces;
		const auto coordinate_data = [&](const unsigned int surface)
		{
			return geometry.data.data() + geometry.blocks[surface].lmap_coord_offset;
		};

		std::vector<surface_charts> charts(surfaces.count);
		for (auto i = 0u; i < surfaces.count; i++)
		{
			const auto& surface = surfaces.surfaces[i];
			const auto& block = geometry.blocks[i];
			if (!block.valid || !block.lmap_coord_offset || surface.lightmapIndex >= images->normal->numElements)
			{
				continue;
			}

			std::vector<coordinate> coordinates(block.vertex_count);
			std::memcpy(coordinates.data(), coordinate_data(i), sizeof(coordinate) * coordinates.size());
			const std::span indices(geometry.indices.data() + geometry.base_indices[i], 3ull * surface.tris.triCount);
			charts[i] = find_charts(coordinates, indices, surface.lightmapIndex, width, height);
		}

		atlas result;
		result.page_size = std::min<unsigned int>(width, max_page_size);
		result.surface_pages.resize(surfaces.count, no_lightmap);

		std::optional<std::vector<std::map<rect, placement>>> pages;
		for (auto count = 1u; count <= max_page_count && !pages; count++)
		{
			pages = pack_pages(charts, result.page_size, count, result.surface_pages);
		}

		if (!pages)
		{
			ZONETOOL_WARNING("gfxworld \"%s\": the lightmap charts do not fit %u pages, the small lightmap is used", world->name, max_page_count);
			return {};
		}

		result.page_count = static_cast<unsigned int>(pages->size());
		for (auto i = 0u; i < surfaces.count; i++)
		{
			if (charts[i].rects.empty())
			{
				continue;
			}

			const auto& page = pages->at(result.surface_pages[i]);
			for (auto vertex = 0u; vertex < charts[i].vertex_rects.size(); vertex++)
			{
				auto* data = coordinate_data(i) + sizeof(coordinate) * vertex;
				const auto& value = page.at(charts[i].rects[charts[i].vertex_rects[vertex]]);
				coordinate uv;
				std::memcpy(&uv, data, sizeof(uv));
				uv[0] = (uv[0] * width - value.source.x + value.x) / result.page_size;
				uv[1] = (uv[1] * height - value.source.y + value.y) / result.page_size;
				std::memcpy(data, &uv, sizeof(uv));
			}
		}

		for (const auto& page : *pages)
		{
			for (const auto& [source, value] : page)
			{
				result.placements.emplace_back(value);
			}
		}

		return result;
	}

	bool convert(const atlas& atlas, target::GfxLightmapAtlasDataTemp* result, utils::memory::allocator& allocator)
	{
		const auto images = find_source_images();
		if (!images || !atlas.page_count)
		{
			return false;
		}

		const auto light_pixels = get_image_pixels(images->secondary);
		const auto direction_pixels = get_image_pixels(images->normal);
		const std::size_t width = images->normal->width;
		const std::size_t height = images->normal->height;
		if (!light_pixels || !direction_pixels || direction_pixels->size() < width * height * 2 * images->normal->numElements)
		{
			return false;
		}

		std::vector<page_images> pages;
		for (auto i = 0u; i < atlas.page_count; i++)
		{
			auto page = make_page(atlas.page_size);
			if (!page)
			{
				return false;
			}

			pages.emplace_back(std::move(*page));
		}

		for (auto lightmap = 0u; lightmap < images->normal->numElements; lightmap++)
		{
			const auto top = decode_light(*light_pixels, images->normal->width, images->normal->height, lightmap * 2ull);
			const auto bottom = decode_light(*light_pixels, images->normal->width, images->normal->height, lightmap * 2ull + 1);
			if (!top || !bottom)
			{
				return false;
			}

			const auto* directions = reinterpret_cast<const std::uint8_t*>(direction_pixels->data()) + width * height * 2 * lightmap;
			for (const auto& value : atlas.placements)
			{
				if (value.source.lightmap == lightmap)
				{
					copy_rect(value, *top->GetImage(0, 0, 0), *bottom->GetImage(0, 0, 0), directions, width, pages[value.page]);
				}
			}
		}

		result->lightmapType = target::GFX_LIGHTMAP_TYPE_REGULAR;
		result->numLightmaps = atlas.page_count;
		for (auto i = 0u; i < atlas.page_count; i++)
		{
			auto& textures = result->lightmaps[i].textures;
			if (!write_texture(pages[i].ambient, DXGI_FORMAT_BC4_UNORM, target::GFX_PF_BC4, textures[0], allocator)
				|| !write_texture(pages[i].light, DXGI_FORMAT_BC6H_UF16, target::GFX_PF_BC6H, textures[1], allocator)
				|| !write_texture(pages[i].direction, DXGI_FORMAT_BC5_UNORM, target::GFX_PF_BC5, textures[2], allocator))
			{
				return false;
			}
		}

		ZONETOOL_INFO("lightmap %zux%zu is repacked to %u pages of %u, %zu charts", width, height, atlas.page_count, atlas.page_size,
			atlas.placements.size());
		return true;
	}
}
