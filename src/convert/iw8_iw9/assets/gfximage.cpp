#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "material.hpp"

#include <formats/images/image_compress.hpp>

#include <DirectXTex.h>

#include <utils/flags.hpp>

#include <bit>
#include <execution>
#include <ranges>

namespace zonetool::iw8::converter::iw9::gfximage
{
	namespace
	{
		std::mutex image_state_mutex;
		std::unordered_set<std::string> dumped_images;
		std::unordered_set<std::string> remapped_sky_images;
		std::unordered_map<std::string, std::array<unsigned char, 4>> average_colors;
		std::unordered_map<std::string, std::function<std::optional<std::string>()>> derived_pixels;
		utils::memory::allocator derived_memory;
		bool terrain_maps_cached = false;
		std::unordered_set<std::string> terrain_combined_maps;
		std::unordered_map<std::string, const GfxImage*> shared_sources;
		std::unordered_multimap<std::size_t, const GfxImage*> sources_by_pixels;

		std::optional<std::string> read_pixels(const GfxImage* asset)
		{
			std::function<std::optional<std::string>()> fn;
			{
				std::lock_guard lock(image_state_mutex);
				if (const auto derived = derived_pixels.find(asset->name); derived != derived_pixels.end())
				{
					fn = derived->second;
				}
			}
			return fn ? fn() : get_image_pixels(asset);
		}

		std::optional<unsigned int> convert_map_type(const GfxImageFlags flags)
		{
			switch (flags & IMG_DISK_FLAG_MAPTYPE_MASK)
			{
			case IMG_DISK_FLAG_MAPTYPE_2D: return zonetool::iw9::IMG_FLAG_MAPTYPE_2D;
			case IMG_DISK_FLAG_MAPTYPE_1D: return zonetool::iw9::IMG_FLAG_MAPTYPE_1D;
			case IMG_DISK_FLAG_MAPTYPE_3D: return zonetool::iw9::IMG_FLAG_MAPTYPE_3D;
			case IMG_DISK_FLAG_MAPTYPE_CUBE: return zonetool::iw9::IMG_FLAG_MAPTYPE_CUBE;
			case IMG_DISK_FLAG_MAPTYPE_ARRAY: return zonetool::iw9::IMG_FLAG_MAPTYPE_ARRAY;
			case IMG_DISK_FLAG_MAPTYPE_CUBE_ARRAY: return zonetool::iw9::IMG_FLAG_MAPTYPE_CUBE_ARRAY;
			default: return {};
			}
		}

		zonetool::iw9::GfxImageFlags convert_flags_with_map_type(const GfxImageFlags flags, const unsigned int map_type)
		{
			auto result = map_type;
			if (flags & IMG_DISK_FLAG_NOPICMIP)
			{
				result |= zonetool::iw9::IMG_FLAG_NOPICMIP;
			}

			if (flags & IMG_DISK_FLAG_NOMIPMAPS)
			{
				result |= zonetool::iw9::IMG_FLAG_NOMIPMAPS;
			}

			if (flags & IMG_DISK_FLAG_GAMMA_SRGB)
			{
				result |= zonetool::iw9::IMG_FLAG_GAMMA_SRGB;
			}

			if (flags & IMG_DISK_FLAG_PACKED_ATLAS)
			{
				result |= zonetool::iw9::IMG_FLAG_PACKED_ATLAS;
			}

			return static_cast<zonetool::iw9::GfxImageFlags>(result);
		}

		zonetool::iw9::XHash image_name(const std::string_view name)
		{
			return name.find('*') != std::string_view::npos ? zonetool::iw9::xhash(name) : zonetool::iw9::xhash_named(name);
		}

		std::size_t get_max_image_size()
		{
			static const auto size = std::stoull(utils::flags::get_flag("max_image_size").value_or("0"));
			return size;
		}

		bool is_terrain_combined_map(const GfxImage* asset)
		{
			std::lock_guard lock(image_state_mutex);
			if (!terrain_maps_cached)
			{
				terrain_combined_maps.clear();
				db_enum_assets(ASSET_TYPE_ST_TERRAIN, [&](void* header)
				{
					const auto* terrain = static_cast<const StTerrain*>(header);
					for (auto i = 0u; terrain && terrain->surfaces && i < terrain->surfaceCount; i++)
					{
						const auto& surface = terrain->surfaces[i];
						if (surface.combinedAlbedoMap && surface.combinedAlbedoMap->name)
						{
							terrain_combined_maps.emplace(surface.combinedAlbedoMap->name);
						}
						if (surface.combinedNogMap && surface.combinedNogMap->name)
						{
							terrain_combined_maps.emplace(surface.combinedNogMap->name);
						}
					}
				});
				terrain_maps_cached = true;
			}

			return asset && asset->name && terrain_combined_maps.contains(asset->name);
		}

		std::uint32_t get_first_level(const GfxImage* asset)
		{
			const auto max_size = get_max_image_size();
			if (!max_size || is_terrain_combined_map(asset))
			{
				return 0;
			}

			auto level = 0u;
			while (level + 1 < asset->levelCount && std::max<std::size_t>(asset->width >> level, asset->height >> level) > max_size)
			{
				level++;
			}

			return level;
		}

		bool has_one_color(const GfxImage* asset, const std::string_view pixels)
		{
			std::size_t row_pitch{};
			std::size_t slice_pitch{};
			return SUCCEEDED(DirectX::ComputePitch(get_dxgi_format(asset->format), asset->width, asset->height, row_pitch, slice_pitch))
				&& slice_pitch > 16 && slice_pitch <= pixels.size() && !std::memcmp(pixels.data(), pixels.data() + 16, slice_pitch - 16);
		}

		std::uint32_t get_smallest_level(const GfxImage* asset)
		{
			auto level = 0u;
			while (level + 1 < asset->levelCount && std::max(asset->width >> level, asset->height >> level) > 16
				&& (asset->width >> (level + 1)) % 4 == 0 && (asset->height >> (level + 1)) % 4 == 0
				&& asset->width >> (level + 1) && asset->height >> (level + 1))
			{
				level++;
			}

			return level;
		}

		std::optional<std::string> drop_levels(const GfxImage* asset, const std::string_view pixels, const std::uint32_t first_level)
		{
			const auto format = get_dxgi_format(asset->format);
			const auto is_3d = (asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) == IMG_DISK_FLAG_MAPTYPE_3D;

			std::string result;
			std::size_t offset{};
			for (auto item = 0u; item < get_image_item_count(asset); item++)
			{
				for (auto level = 0u; level < std::max<std::uint32_t>(1, asset->levelCount); level++)
				{
					std::size_t row_pitch{};
					std::size_t slice_pitch{};
					if (FAILED(DirectX::ComputePitch(format, std::max(1, asset->width >> level), std::max(1, asset->height >> level), row_pitch, slice_pitch)))
					{
						return {};
					}

					const auto size = slice_pitch * (is_3d ? std::max(1, asset->depth >> level) : 1);
					const auto padded_size = (size + 15) & ~static_cast<std::size_t>(15);
					if (offset + padded_size > pixels.size())
					{
						return {};
					}

					if (level >= first_level)
					{
						result.append(pixels.substr(offset, padded_size));
					}

					offset += padded_size;
				}
			}

			if (offset != pixels.size())
			{
				return {};
			}

			return result;
		}

		std::optional<DirectX::Image> get_average_level(const GfxImage* asset, const std::string_view pixels)
		{
			DirectX::Image image{};
			image.format = get_dxgi_format(asset->format);

			std::size_t offset{};
			for (auto level = 0u; level < std::max<std::uint32_t>(1, asset->levelCount); level++)
			{
				image.width = std::max(1, asset->width >> level);
				image.height = std::max(1, asset->height >> level);
				if (FAILED(DirectX::ComputePitch(image.format, image.width, image.height, image.rowPitch, image.slicePitch))
					|| offset + image.slicePitch > pixels.size())
				{
					return {};
				}

				image.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data())) + offset;
				offset += (image.slicePitch + 15) & ~static_cast<std::size_t>(15);
				if (image.width <= 64 && image.height <= 64)
				{
					break;
				}
			}

			return image;
		}

		void store_average_color(const GfxImage* asset, const std::string_view pixels)
		{
			if ((asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_2D)
			{
				return;
			}

			const auto level = get_average_level(asset, pixels);
			if (!level)
			{
				return;
			}

			const auto format = DirectX::IsSRGB(level->format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
			DirectX::ScratchImage decoded;
			if (level->format != format)
			{
				const auto result = DirectX::IsCompressed(level->format)
					? DirectX::Decompress(*level, format, decoded)
					: DirectX::Convert(*level, format, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
				if (FAILED(result))
				{
					return;
				}
			}

			const auto& image = decoded.GetImageCount() ? *decoded.GetImage(0, 0, 0) : *level;
			std::array<std::size_t, 4> sums{};
			for (std::size_t row = 0; row < image.height; row++)
			{
				for (std::size_t column = 0; column < image.width; column++)
				{
					for (std::size_t channel = 0; channel < 4; channel++)
					{
						sums[channel] += image.pixels[row * image.rowPitch + column * 4 + channel];
					}
				}
			}

			std::array<unsigned char, 4> avg{};
			for (std::size_t channel = 0; channel < 4; channel++)
			{
				avg[channel] = static_cast<unsigned char>(sums[channel] / (image.width * image.height));
			}

			std::lock_guard lock(image_state_mutex);
			average_colors[asset->name] = avg;
		}

		constexpr unsigned char min_mean_occlusion = 48;

		bool has_specular_occlusion(const GfxImage* asset, const std::string_view pixels)
		{
			if (asset->semantic != TS_NORMAL_OCCLUSION_GLOSS_MAP
				|| asset->format != GFX_PF_BC7
				|| (asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_2D)
			{
				return false;
			}

			const auto level = get_average_level(asset, pixels);
			if (!level)
			{
				return false;
			}

			DirectX::ScratchImage decoded;
			if (FAILED(DirectX::Decompress(*level, DXGI_FORMAT_R8G8B8A8_UNORM, decoded)))
			{
				return false;
			}

			const auto* image = decoded.GetImage(0, 0, 0);
			if (!image || !image->width || !image->height)
			{
				return false;
			}

			std::uint64_t sum = 0;
			for (std::size_t row = 0; row < image->height; row++)
			{
				for (std::size_t column = 0; column < image->width; column++)
				{
					sum += image->pixels[row * image->rowPitch + column * 4 + 2];
				}
			}

			return (sum / (image->width * image->height)) < min_mean_occlusion;
		}

		std::optional<std::string> fill_normal_occlusion(const GfxImage* asset, const std::string_view pixels)
		{
			const auto src_format = get_dxgi_format(asset->format);
			std::string result;
			std::size_t offset{};
			for (auto item = 0u; item < get_image_item_count(asset); item++)
			{
				for (auto level = 0u; level < std::max<std::uint32_t>(1, asset->levelCount); level++)
				{
					const auto width = std::max(1, asset->width >> level);
					const auto height = std::max(1, asset->height >> level);
					std::size_t row_pitch{};
					std::size_t slice_pitch{};
					if (FAILED(DirectX::ComputePitch(src_format, width, height, row_pitch, slice_pitch)))
					{
						return {};
					}

					const auto padded_size = (slice_pitch + 15) & ~static_cast<std::size_t>(15);
					if (offset + padded_size > pixels.size())
					{
						return {};
					}

					const DirectX::Image src{
						static_cast<std::size_t>(width),
						static_cast<std::size_t>(height),
						src_format,
						row_pitch,
						slice_pitch,
						reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data())) + offset,
					};

					DirectX::ScratchImage rgba;
					if (FAILED(DirectX::Decompress(src, DXGI_FORMAT_R8G8B8A8_UNORM, rgba)))
					{
						return {};
					}

					const auto* dst = rgba.GetImage(0, 0, 0);
					for (std::size_t row = 0; row < dst->height; row++)
					{
						for (std::size_t column = 0; column < dst->width; column++)
						{
							dst->pixels[row * dst->rowPitch + column * 4 + 2] = 255;
						}
					}

					const auto compressed = image_compress::compress(rgba, DXGI_FORMAT_BC7_UNORM, DirectX::TEX_COMPRESS_BC7_QUICK);
					if (!compressed)
					{
						return {};
					}

					const auto* out = compressed->GetImage(0, 0, 0);
					if (!out || out->slicePitch > compressed->GetPixelsSize())
					{
						return {};
					}

					result.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
					const auto out_padded = (out->slicePitch + 15) & ~static_cast<std::size_t>(15);
					result.append(out_padded - out->slicePitch, '\0');
					offset += padded_size;
				}
			}

			if (offset != pixels.size())
			{
				return {};
			}

			return result;
		}

		std::optional<std::string> remap_octahedron_sky(const GfxImage* asset, const std::string_view pixels)
		{
			if ((asset->format != GFX_PF_BC6H && asset->format != GFX_PF_BC6HS)
				|| (asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_2D)
			{
				return {};
			}

			const auto src_format = get_dxgi_format(asset->format);
			std::string result;
			std::size_t offset{};
			for (auto item = 0u; item < get_image_item_count(asset); item++)
			{
				for (auto level = 0u; level < std::max<std::uint32_t>(1, asset->levelCount); level++)
				{
					const auto width = std::max(1, asset->width >> level);
					const auto height = std::max(1, asset->height >> level);
					std::size_t row_pitch{};
					std::size_t slice_pitch{};
					if (FAILED(DirectX::ComputePitch(src_format, width, height, row_pitch, slice_pitch)))
					{
						return {};
					}

					const auto padded_size = (slice_pitch + 15) & ~static_cast<std::size_t>(15);
					if (offset + padded_size > pixels.size())
					{
						return {};
					}

					const DirectX::Image src{
						static_cast<std::size_t>(width),
						static_cast<std::size_t>(height),
						src_format,
						row_pitch,
						slice_pitch,
						reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data())) + offset,
					};

					DirectX::ScratchImage decoded;
					if (FAILED(DirectX::Decompress(src, DXGI_FORMAT_R32G32B32A32_FLOAT, decoded)))
					{
						return {};
					}

					const auto* src_img = decoded.GetImage(0, 0, 0);
					if (!src_img || !src_img->width || !src_img->height)
					{
						return {};
					}

					DirectX::ScratchImage remapped;
					if (FAILED(remapped.Initialize2D(DXGI_FORMAT_R32G32B32A32_FLOAT, width, height, 1, 1)))
					{
						return {};
					}

					const auto* dst_img = remapped.GetImage(0, 0, 0);
					const auto w_f = static_cast<float>(width);
					const auto h_f = static_cast<float>(height);
					for (std::size_t y = 0; y < dst_img->height; y++)
					{
						auto* dst_row = reinterpret_cast<float*>(dst_img->pixels + y * dst_img->rowPitch);
						const auto v = (static_cast<float>(y) + 0.5f) / h_f;
						for (std::size_t x = 0; x < dst_img->width; x++)
						{
							const auto u = (static_cast<float>(x) + 0.5f) / w_f;
							const auto u_src = 0.5f * (v - u) + 0.5f;
							const auto v_src = 0.5f * (u + v);
							const auto fx = std::clamp(u_src * w_f - 0.5f, 0.0f, w_f - 1.0f);
							const auto fy = std::clamp(v_src * h_f - 0.5f, 0.0f, h_f - 1.0f);

							const auto x0 = static_cast<std::size_t>(fx);
							const auto y0 = static_cast<std::size_t>(fy);
							const auto x1 = std::min(x0 + 1, src_img->width - 1);
							const auto y1 = std::min(y0 + 1, src_img->height - 1);
							const auto tx = fx - static_cast<float>(x0);
							const auto ty = fy - static_cast<float>(y0);

							const auto* p00 = reinterpret_cast<const float*>(src_img->pixels + y0 * src_img->rowPitch) + x0 * 4;
							const auto* p10 = reinterpret_cast<const float*>(src_img->pixels + y0 * src_img->rowPitch) + x1 * 4;
							const auto* p01 = reinterpret_cast<const float*>(src_img->pixels + y1 * src_img->rowPitch) + x0 * 4;
							const auto* p11 = reinterpret_cast<const float*>(src_img->pixels + y1 * src_img->rowPitch) + x1 * 4;

							for (std::size_t c = 0; c < 4; c++)
							{
								const auto top = p00[c] + (p10[c] - p00[c]) * tx;
								const auto bot = p01[c] + (p11[c] - p01[c]) * tx;
								dst_row[x * 4 + c] = top + (bot - top) * ty;
							}
						}
					}

					const auto compressed = image_compress::compress(remapped, src_format, DirectX::TEX_COMPRESS_DEFAULT);
					if (!compressed)
					{
						return {};
					}

					const auto* out = compressed->GetImage(0, 0, 0);
					if (!out || out->slicePitch > compressed->GetPixelsSize())
					{
						return {};
					}

					result.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
					const auto out_padded = (out->slicePitch + 15) & ~static_cast<std::size_t>(15);
					result.append(out_padded - out->slicePitch, '\0');
					offset += padded_size;
				}
			}

			if (offset != pixels.size())
			{
				return {};
			}

			return result;
		}

		std::optional<std::string> generate_mips(const GfxImage* asset, const std::string_view pixels)
		{
			DirectX::Image image{asset->width, asset->height, get_dxgi_format(asset->format)};
			if (asset->levelCount > 1 || asset->width % 4 || asset->height % 4 || get_image_item_count(asset) != 1
				|| (asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_2D || !DirectX::IsCompressed(image.format)
				|| FAILED(DirectX::ComputePitch(image.format, image.width, image.height, image.rowPitch, image.slicePitch)) || image.slicePitch > pixels.size())
			{
				return {};
			}

			image.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data()));
			DirectX::ScratchImage decoded, chain;
			if (FAILED(DirectX::Decompress(image, DirectX::IsSRGB(image.format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM, decoded))
				|| FAILED(DirectX::GenerateMipMaps(*decoded.GetImage(0, 0, 0), DirectX::TEX_FILTER_LINEAR | DirectX::TEX_FILTER_FORCE_NON_WIC, 0, chain)))
			{
				return {};
			}

			const auto compressed = image_compress::compress(chain, image.format, DirectX::TEX_COMPRESS_BC7_QUICK);
			if (!compressed)
			{
				return {};
			}

			std::string result(pixels.substr(0, image.slicePitch));
			result.resize((result.size() + 15) & ~static_cast<std::size_t>(15));
			for (std::size_t level = 1; level < compressed->GetMetadata().mipLevels; level++)
			{
				const auto* out = compressed->GetImage(level, 0, 0);
				result.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
				result.resize((result.size() + 15) & ~static_cast<std::size_t>(15));
			}

			return result;
		}

		zonetool::iw9::GfxImage* convert_internal(const GfxImage* asset, utils::memory::allocator& allocator, const bool remap_sky, const bool is_mask = false)
		{
			const auto format = zonetool::iw8::converter::iw9::gfximage::convert_format(asset->format);
			if (!format)
			{
				ZONETOOL_WARNING("Image \"%s\" has the format %d, IW9 has no equivalent", asset->name, asset->format);
				return nullptr;
			}

			const auto map_type = convert_map_type(asset->flags);
			if (!map_type)
			{
				ZONETOOL_WARNING("Image \"%s\" has the map type 0x%X, IW9 has no equivalent", asset->name, asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK);
				return nullptr;
			}

			auto pixels = read_pixels(asset);
			if (!pixels)
			{
				ZONETOOL_WARNING("Cannot read the pixels of image \"%s\"", asset->name);
				return nullptr;
			}

			GfxImage with_mips{};
			if (auto generated = is_mask ? generate_mips(asset, *pixels) : std::nullopt)
			{
				pixels = std::move(generated);
				with_mips = *asset;
				with_mips.levelCount = static_cast<unsigned char>(std::bit_width(static_cast<unsigned int>(std::max(asset->width, asset->height))));
				asset = &with_mips;
			}

			if (remap_sky)
			{
				if (auto remapped = remap_octahedron_sky(asset, *pixels))
				{
					pixels = std::move(remapped);
				}
			}

			if (has_specular_occlusion(asset, *pixels))
			{
				if (auto fixed = fill_normal_occlusion(asset, *pixels))
				{
					pixels = std::move(fixed);
				}
			}

			store_average_color(asset, *pixels);

			bool is_derived = false;
			{
				std::lock_guard lock(image_state_mutex);
				is_derived = derived_pixels.contains(asset->name);
			}
			auto first_level = is_derived && has_one_color(asset, *pixels) ? get_smallest_level(asset) : get_first_level(asset);
			if (first_level)
			{
				if (auto trimmed = drop_levels(asset, *pixels, first_level))
				{
					pixels = std::move(trimmed);
				}
				else
				{
					ZONETOOL_WARNING("Cannot reduce the size of image \"%s\"", asset->name);
					first_level = 0;
				}
			}

			const auto is_3d = *map_type == zonetool::iw9::IMG_FLAG_MAPTYPE_3D;

			const auto result = allocator.allocate<zonetool::iw9::GfxImage>();
			result->name = image_name(asset->name);
			result->flags = convert_flags_with_map_type(asset->flags, *map_type);
			result->totalSize = static_cast<unsigned int>(pixels->size());
			result->unknown1C = asset->semanticSpecific.maxMipMap;
			result->width = static_cast<unsigned short>(std::max(1, asset->width >> first_level));
			result->height = static_cast<unsigned short>(std::max(1, asset->height >> first_level));
			result->depth = static_cast<unsigned short>(is_3d ? std::max(1, asset->depth >> first_level) : asset->depth);
			result->numElements = asset->numElements;
			result->format = *format;
			result->unknown2B = static_cast<char>((asset->semantic & 0xF) | (asset->category << 4));
			result->levelCount = static_cast<unsigned char>(std::max<std::uint32_t>(1, asset->levelCount) - first_level);
			if (result->levelCount <= 1)
			{
				result->flags = static_cast<zonetool::iw9::GfxImageFlags>(result->flags | zonetool::iw9::IMG_FLAG_NOMIPMAPS);
			}
			result->unknown2D = static_cast<char>(asset->unknown);

			if (asset->flags & IMG_DISK_FLAG_PACKED_ATLAS)
			{
				result->packedAtlasDataSize = asset->atlasInfo.packedAtlasDataSize;
				result->packedAtlasData = allocator.allocate_array<char>(asset->atlasInfo.packedAtlasDataSize);
				std::memcpy(result->packedAtlasData, asset->packedAtlasData, asset->atlasInfo.packedAtlasDataSize);
			}
			else
			{
				std::memcpy(&result->packedAtlasDataSize, &asset->atlasInfo, sizeof(result->packedAtlasDataSize));
			}

			result->pixels.residentData = allocator.allocate_array<char>(pixels->size());
			std::memcpy(result->pixels.residentData, pixels->data(), pixels->size());
			return result;
		}
	}

	std::optional<std::array<unsigned char, 4>> get_average_color(const GfxImage* asset)
	{
		std::lock_guard lock(image_state_mutex);
		const auto average = average_colors.find(asset->name);
		return average != average_colors.end() ? average->second : std::optional<std::array<unsigned char, 4>>{};
	}

	std::optional<unsigned char> convert_format(const GfxPixelFormat format)
	{
		switch (format)
		{
		case GFX_PF_R8: return zonetool::iw9::GFX_PF_R8;
		case GFX_PF_A8: return zonetool::iw9::GFX_PF_A8;
		case GFX_PF_L8: return zonetool::iw9::GFX_PF_L8;
		case GFX_PF_R8G8: return zonetool::iw9::GFX_PF_R8G8;
		case GFX_PF_L8A8: return zonetool::iw9::GFX_PF_L8A8;
		case GFX_PF_R8G8B8A8: return zonetool::iw9::GFX_PF_R8G8B8A8;
		case GFX_PF_R8G8B8A8_SRGB: return zonetool::iw9::GFX_PF_R8G8B8A8_SRGB;
		case GFX_PF_R8_SNORM: return zonetool::iw9::GFX_PF_R8_SNORM;
		case GFX_PF_R8G8_SNORM: return zonetool::iw9::GFX_PF_R8G8_SNORM;
		case GFX_PF_R16: return zonetool::iw9::GFX_PF_R16;
		case GFX_PF_R16G16: return zonetool::iw9::GFX_PF_R16G16;
		case GFX_PF_R16G16B16A16: return zonetool::iw9::GFX_PF_R16G16B16A16;
		case GFX_PF_R16_SNORM: return zonetool::iw9::GFX_PF_R16_SNORM;
		case GFX_PF_R16F: return zonetool::iw9::GFX_PF_R16F;
		case GFX_PF_R16G16F: return zonetool::iw9::GFX_PF_R16G16F;
		case GFX_PF_R16G16B16A16F: return zonetool::iw9::GFX_PF_R16G16B16A16F;
		case GFX_PF_R32F: return zonetool::iw9::GFX_PF_R32F;
		case GFX_PF_R32G32F: return zonetool::iw9::GFX_PF_R32G32F;
		case GFX_PF_R32G32B32A32F: return zonetool::iw9::GFX_PF_R32G32B32A32F;
		case GFX_PF_D16: return zonetool::iw9::GFX_PF_D16;
		case GFX_PF_D32F: return zonetool::iw9::GFX_PF_D32F;
		case GFX_PF_D32F_S8: return zonetool::iw9::GFX_PF_D32F_S8;
		case GFX_PF_R8_UINT: return zonetool::iw9::GFX_PF_R8_UINT;
		case GFX_PF_R16_UINT: return zonetool::iw9::GFX_PF_R16_UINT;
		case GFX_PF_R32_UINT: return zonetool::iw9::GFX_PF_R32_UINT;
		case GFX_PF_R32G32_UINT: return zonetool::iw9::GFX_PF_R32G32_UINT;
		case GFX_PF_R32G32B32A32_UINT: return zonetool::iw9::GFX_PF_R32G32B32A32_UINT;
		case GFX_PF_R10G10B10A2_UINT: return zonetool::iw9::GFX_PF_R10G10B10A2_UINT;
		case GFX_PF_R5G6B5: return zonetool::iw9::GFX_PF_R5G6B5;
		case GFX_PF_R10G10B10A2: return zonetool::iw9::GFX_PF_R10G10B10A2;
		case GFX_PF_R9G9B9E5_SHAREDEXP: return zonetool::iw9::GFX_PF_R9G9B9E5_SHAREDEXP;
		case GFX_PF_R11G11B10F: return zonetool::iw9::GFX_PF_R11G11B10F;
		case GFX_PF_BC1: return zonetool::iw9::GFX_PF_BC1;
		case GFX_PF_BC1_SRGB: return zonetool::iw9::GFX_PF_BC1_SRGB;
		case GFX_PF_BC2: return zonetool::iw9::GFX_PF_BC2;
		case GFX_PF_BC2_SRGB: return zonetool::iw9::GFX_PF_BC2_SRGB;
		case GFX_PF_BC3: return zonetool::iw9::GFX_PF_BC3;
		case GFX_PF_BC3_SRGB: return zonetool::iw9::GFX_PF_BC3_SRGB;
		case GFX_PF_BC4: return zonetool::iw9::GFX_PF_BC4;
		case GFX_PF_BC5: return zonetool::iw9::GFX_PF_BC5;
		case GFX_PF_BC5S: return zonetool::iw9::GFX_PF_BC5S;
		case GFX_PF_BC6H: return zonetool::iw9::GFX_PF_BC6H;
		case GFX_PF_BC6HS: return zonetool::iw9::GFX_PF_BC6HS;
		case GFX_PF_BC7: return zonetool::iw9::GFX_PF_BC7;
		case GFX_PF_BC7_SRGB: return zonetool::iw9::GFX_PF_BC7_SRGB;
		case GFX_PF_R8G8B8A8_SNORM: return zonetool::iw9::GFX_PF_R8G8B8A8_SNORM;
		default: return {};
		}
	}

	std::optional<zonetool::iw9::GfxImageFlags> convert_flags(const GfxImageFlags flags)
	{
		const auto map_type = convert_map_type(flags);
		if (!map_type)
		{
			return {};
		}

		return convert_flags_with_map_type(flags, *map_type);
	}

	zonetool::iw9::GfxImage* convert(const GfxImage* asset, utils::memory::allocator& allocator)
	{
		return convert_internal(asset, allocator, false);
	}

	void dump_mask(GfxImage* asset)
	{
		{
			std::lock_guard lock(image_state_mutex);
			if (!dumped_images.emplace(asset->name).second)
			{
				return;
			}
		}

		utils::memory::allocator allocator;
		if (const auto converted = convert_internal(asset, allocator, false, true))
		{
			zonetool::iw9::gfx_image::dump(converted);
			add_csv_row("image", zonetool::iw9::xhash_name(converted->name));
		}
	}

	void dump(GfxImage* asset)
	{
		{
			std::lock_guard lock(image_state_mutex);
			if (!dumped_images.emplace(asset->name).second)
			{
				return;
			}
		}

		utils::memory::allocator allocator;
		if (const auto converted = convert(asset, allocator))
		{
			zonetool::iw9::gfx_image::dump(converted);
			add_csv_row("image", zonetool::iw9::xhash_name(converted->name));
			if (std::string_view(asset->name).starts_with("compass_map_"))
			{
				material::dump_compass_material(asset);
			}
		}
	}

	void dump_octahedron_sky(GfxImage* asset)
	{
		{
			std::lock_guard lock(image_state_mutex);
			if (!asset || !asset->name || !remapped_sky_images.emplace(asset->name).second)
			{
				return;
			}
			dumped_images.emplace(asset->name);
		}
		utils::memory::allocator allocator;
		if (const auto converted = convert_internal(asset, allocator, true))
		{
			zonetool::iw9::gfx_image::dump(converted);
			add_csv_row("image", zonetool::iw9::xhash_name(converted->name));
		}
	}

	namespace
	{
		using pixel_remap = std::function<void(const std::uint8_t* source, std::uint8_t* target, bool srgb)>;

		zonetool::iw9::GfxImage* dump_remapped(const GfxImage* asset, const std::string& suffix, const zonetool::iw9::TextureSemantic semantic,
			const pixel_remap& remap, utils::memory::allocator& allocator, const bool single_channel = false)
		{
			if (!asset || !asset->name)
			{
				return nullptr;
			}

			const auto out_name = std::string(asset->name) + suffix;
			const auto result = allocator.allocate<zonetool::iw9::GfxImage>();
			result->name = zonetool::iw9::xhash_named(out_name);
			if (!dumped_images.emplace(out_name).second)
			{
				return result;
			}

			const auto* loaded = static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, asset->name));
			const auto* source = loaded ? loaded : asset;
			const auto pixels = read_pixels(source);
			const auto src_format = get_dxgi_format(source->format);
			if (!pixels || !source->width || !source->height || src_format == DXGI_FORMAT_UNKNOWN)
			{
				ZONETOOL_WARNING("Cannot remap image \"%s\" to \"%s\"", asset->name, out_name.data());
				return nullptr;
			}

			std::size_t row_pitch{};
			std::size_t slice_pitch{};
			if (FAILED(DirectX::ComputePitch(src_format, source->width, source->height, row_pitch, slice_pitch))
				|| slice_pitch > pixels->size())
			{
				return nullptr;
			}

			const DirectX::Image mip0{
				source->width,
				source->height,
				src_format,
				row_pitch,
				slice_pitch,
				reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels->data())),
			};

			const auto srgb = DirectX::IsSRGB(src_format);
			const auto decode_format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
			DirectX::ScratchImage decoded;
			if (src_format != decode_format)
			{
				const auto hr = DirectX::IsCompressed(src_format)
					? DirectX::Decompress(mip0, decode_format, decoded)
					: DirectX::Convert(mip0, decode_format, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
				if (FAILED(hr))
				{
					return nullptr;
				}
			}

			DirectX::ScratchImage remapped;
			if (FAILED(remapped.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, source->width, source->height, 1, 1)))
			{
				return nullptr;
			}

			const auto* src_img = decoded.GetImageCount() ? decoded.GetImage(0, 0, 0) : &mip0;
			const auto* dst_img = remapped.GetImage(0, 0, 0);
			for (std::size_t row = 0; row < source->height; row++)
			{
				for (std::size_t col = 0; col < source->width; col++)
				{
					remap(src_img->pixels + row * src_img->rowPitch + col * 4, dst_img->pixels + row * dst_img->rowPitch + col * 4, srgb);
				}
			}

			DirectX::ScratchImage mip_chain;
			const DirectX::ScratchImage* to_compress = &remapped;
			if (SUCCEEDED(DirectX::GenerateMipMaps(*dst_img, DirectX::TEX_FILTER_LINEAR | DirectX::TEX_FILTER_FORCE_NON_WIC, 0, mip_chain)))
			{
				to_compress = &mip_chain;
			}

			const auto compressed = image_compress::compress(*to_compress, single_channel ? DXGI_FORMAT_BC4_UNORM : DXGI_FORMAT_BC7_UNORM, DirectX::TEX_COMPRESS_BC7_QUICK);
			if (!compressed)
			{
				return nullptr;
			}

			std::string compressed_bytes;
			const auto level_count = static_cast<unsigned char>(compressed->GetMetadata().mipLevels);
			for (std::size_t level = 0; level < level_count; level++)
			{
				const auto* out = compressed->GetImage(level, 0, 0);
				if (!out)
				{
					return nullptr;
				}

				compressed_bytes.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
				const auto padded = (out->slicePitch + 15) & ~static_cast<std::size_t>(15);
				compressed_bytes.append(padded - out->slicePitch, '\0');
			}

			utils::memory::allocator dump_alloc;
			zonetool::iw9::GfxImage* dump_img = dump_alloc.allocate<zonetool::iw9::GfxImage>();
			dump_img->name = result->name;
			dump_img->flags = level_count <= 1
				? static_cast<zonetool::iw9::GfxImageFlags>(zonetool::iw9::IMG_FLAG_MAPTYPE_2D | zonetool::iw9::IMG_FLAG_NOMIPMAPS)
				: zonetool::iw9::IMG_FLAG_MAPTYPE_2D;
			dump_img->totalSize = static_cast<unsigned int>(compressed_bytes.size());
			dump_img->width = source->width;
			dump_img->height = source->height;
			dump_img->depth = 1;
			dump_img->numElements = 1;
			dump_img->format = static_cast<unsigned char>(single_channel ? zonetool::iw9::GFX_PF_BC4 : zonetool::iw9::GFX_PF_BC7);
			dump_img->unknown2B = static_cast<char>((semantic & 0xF) | (zonetool::iw9::IMG_CATEGORY_LOAD_FROM_FILE << 4));
			dump_img->levelCount = level_count;
			dump_img->pixels.residentData = dump_alloc.allocate_array<char>(compressed_bytes.size());
			std::memcpy(dump_img->pixels.residentData, compressed_bytes.data(), compressed_bytes.size());

			zonetool::iw9::gfx_image::dump(dump_img);
			add_csv_row("image", zonetool::iw9::xhash_name(dump_img->name));
			return result;
		}
	}

	zonetool::iw9::GfxImage* dump_multiply_alpha(const GfxImage* asset, utils::memory::allocator& allocator)
	{
		return dump_remapped(asset, "_mul_alpha", zonetool::iw9::TS_2D, [](const std::uint8_t* source, std::uint8_t* target, const bool srgb)
		{
			const auto to_linear = [srgb](const std::uint8_t v)
			{
				const auto c = v / 255.0f;
				return !srgb ? c : (c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f));
			};

			const auto lum = 0.2126f * to_linear(source[0]) + 0.7152f * to_linear(source[1]) + 0.0722f * to_linear(source[2]);
			const auto a = std::sqrt(std::clamp(1.0f - lum, 0.0f, 1.0f) * (source[3] / 255.0f));
			std::memset(target, static_cast<std::uint8_t>(std::lround(a * 255.0f)), 4);
		}, allocator);
	}

	zonetool::iw9::GfxImage* dump_mask_height(const GfxImage* asset, utils::memory::allocator& allocator)
	{
		return dump_remapped(asset, "_height", zonetool::iw9::TS_2D, [](const std::uint8_t* source, std::uint8_t* target, const bool)
		{
			std::memset(target, source[1], 4);
		}, allocator, true);
	}

	zonetool::iw9::GfxImage* dump_water_normal(const GfxImage* asset, utils::memory::allocator& allocator)
	{
		return dump_remapped(asset, "_water_nog", zonetool::iw9::TS_NORMAL_OCCLUSION_GLOSS_MAP, [](const std::uint8_t* source, std::uint8_t* target, bool)
		{
			target[0] = 255;
			target[1] = source[1];
			target[2] = 255;
			target[3] = source[0];
		}, allocator);
	}

	std::pair<zonetool::iw9::GfxImage*, zonetool::iw9::GfxImage*> dump_additive_emissive_mask(const GfxImage* asset,
		utils::memory::allocator& allocator)
	{
		if (!asset || !asset->name)
		{
			return {};
		}

		const auto emissive_name = std::string(asset->name) + "_add_emissive";
		const auto mask_name = std::string(asset->name) + "_add_mask";
		const auto emissive_res = allocator.allocate<zonetool::iw9::GfxImage>();
		emissive_res->name = zonetool::iw9::xhash_named(emissive_name);
		const auto mask_res = allocator.allocate<zonetool::iw9::GfxImage>();
		mask_res->name = zonetool::iw9::xhash_named(mask_name);

		const auto need_emissive = dumped_images.emplace(emissive_name).second;
		const auto need_mask = dumped_images.emplace(mask_name).second;
		if (!need_emissive && !need_mask)
		{
			return {emissive_res, mask_res};
		}

		const auto* loaded = static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, asset->name));
		const auto* source = loaded ? loaded : asset;
		const auto pixels = read_pixels(source);
		const auto src_format = get_dxgi_format(source->format);
		if (!pixels || !source->width || !source->height || src_format == DXGI_FORMAT_UNKNOWN)
		{
			ZONETOOL_WARNING("Cannot convert additive light image \"%s\"", asset->name);
			return {};
		}

		std::size_t row_pitch{};
		std::size_t slice_pitch{};
		if (FAILED(DirectX::ComputePitch(src_format, source->width, source->height, row_pitch, slice_pitch))
			|| slice_pitch > pixels->size())
		{
			return {};
		}

		const DirectX::Image mip0{
			source->width,
			source->height,
			src_format,
			row_pitch,
			slice_pitch,
			reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels->data())),
		};

		const auto srgb = DirectX::IsSRGB(src_format);
		const auto decode_format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
		DirectX::ScratchImage decoded;
		if (src_format != decode_format)
		{
			const auto hr = DirectX::IsCompressed(src_format)
				? DirectX::Decompress(mip0, decode_format, decoded)
				: DirectX::Convert(mip0, decode_format, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
			if (FAILED(hr))
			{
				return {};
			}
		}

		const auto* src_img = decoded.GetImageCount() ? decoded.GetImage(0, 0, 0) : &mip0;
		const auto to_linear = [srgb](const std::uint8_t v)
		{
			const auto c = v / 255.0f;
			return !srgb ? c : (c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f));
		};
		const auto linear_to_srgb_byte = [](const float v)
		{
			const auto c = std::clamp(v, 0.0f, 1.0f);
			const auto s = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
			return static_cast<std::uint8_t>(std::lround(std::clamp(s, 0.0f, 1.0f) * 255.0f));
		};

		double sum_rgb[3]{};
		for (std::size_t row = 0; row < source->height; row++)
		{
			for (std::size_t col = 0; col < source->width; col++)
			{
				const auto* s = src_img->pixels + row * src_img->rowPitch + col * 4;
				const auto a = s[3] / 255.0f;
				const auto r = to_linear(s[0]) * a;
				const auto g = to_linear(s[1]) * a;
				const auto b = to_linear(s[2]) * a;
				if (std::max({r, g, b}) > 1e-4f)
				{
					sum_rgb[0] += r;
					sum_rgb[1] += g;
					sum_rgb[2] += b;
				}
			}
		}

		const auto max_sum = std::max({sum_rgb[0], sum_rgb[1], sum_rgb[2]});
		const std::array<float, 3> fallback_rgb = max_sum > 0.0
			? std::array<float, 3>{static_cast<float>(sum_rgb[0] / max_sum), static_cast<float>(sum_rgb[1] / max_sum), static_cast<float>(sum_rgb[2] / max_sum)}
			: std::array<float, 3>{1.0f, 1.0f, 1.0f};

		DirectX::ScratchImage emissive_img;
		DirectX::ScratchImage mask_img;
		if (FAILED(emissive_img.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, source->width, source->height, 1, 1))
			|| FAILED(mask_img.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, source->width, source->height, 1, 1)))
		{
			return {};
		}

		const auto* dst_emissive = emissive_img.GetImage(0, 0, 0);
		const auto* dst_mask = mask_img.GetImage(0, 0, 0);
		for (std::size_t row = 0; row < source->height; row++)
		{
			for (std::size_t col = 0; col < source->width; col++)
			{
				const auto* s = src_img->pixels + row * src_img->rowPitch + col * 4;
				const auto a = s[3] / 255.0f;
				const auto r = to_linear(s[0]) * a;
				const auto g = to_linear(s[1]) * a;
				const auto b = to_linear(s[2]) * a;
				const auto m = std::clamp(std::max({r, g, b}), 0.0f, 1.0f);
				const auto byte_m = static_cast<std::uint8_t>(std::lround(m * 255.0f));
				std::memset(dst_mask->pixels + row * dst_mask->rowPitch + col * 4, byte_m, 4);

				auto* e = dst_emissive->pixels + row * dst_emissive->rowPitch + col * 4;
				if (m > 1e-4f)
				{
					e[0] = linear_to_srgb_byte(r / m);
					e[1] = linear_to_srgb_byte(g / m);
					e[2] = linear_to_srgb_byte(b / m);
				}
				else
				{
					e[0] = linear_to_srgb_byte(fallback_rgb[0]);
					e[1] = linear_to_srgb_byte(fallback_rgb[1]);
					e[2] = linear_to_srgb_byte(fallback_rgb[2]);
				}
				e[3] = 255;
			}
		}

		const auto dump_derived = [&](DirectX::ScratchImage& img, const DXGI_FORMAT bc_format, const zonetool::iw9::GfxPixelFormat iw9_format,
			const zonetool::iw9::XHash out_hash, const bool is_srgb)
		{
			DirectX::ScratchImage mip_chain;
			const DirectX::ScratchImage* to_compress = &img;
			if (source->levelCount > 1 && (source->width > 1 || source->height > 1)
				&& SUCCEEDED(DirectX::GenerateMipMaps(*img.GetImage(0, 0, 0), DirectX::TEX_FILTER_LINEAR | DirectX::TEX_FILTER_FORCE_NON_WIC, 0, mip_chain)))
			{
				to_compress = &mip_chain;
			}

			const auto compressed = image_compress::compress(*to_compress, bc_format, DirectX::TEX_COMPRESS_BC7_QUICK);
			if (!compressed)
			{
				return false;
			}

			std::string compressed_bytes;
			const auto level_count = static_cast<unsigned char>(compressed->GetMetadata().mipLevels);
			for (std::size_t level = 0; level < level_count; level++)
			{
				const auto* out = compressed->GetImage(level, 0, 0);
				if (!out)
				{
					return false;
				}

				compressed_bytes.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
				const auto padded = (out->slicePitch + 15) & ~static_cast<std::size_t>(15);
				compressed_bytes.append(padded - out->slicePitch, '\0');
			}

			utils::memory::allocator dump_alloc;
			const auto dump_img = dump_alloc.allocate<zonetool::iw9::GfxImage>();
			dump_img->name = out_hash;
			auto flags = static_cast<unsigned int>(zonetool::iw9::IMG_FLAG_MAPTYPE_2D);
			if (level_count <= 1)
			{
				flags |= zonetool::iw9::IMG_FLAG_NOMIPMAPS;
			}
			if (is_srgb)
			{
				flags |= zonetool::iw9::IMG_FLAG_GAMMA_SRGB;
			}
			dump_img->flags = static_cast<zonetool::iw9::GfxImageFlags>(flags);
			dump_img->totalSize = static_cast<unsigned int>(compressed_bytes.size());
			dump_img->width = source->width;
			dump_img->height = source->height;
			dump_img->depth = 1;
			dump_img->numElements = 1;
			dump_img->format = static_cast<unsigned char>(iw9_format);
			dump_img->unknown2B = static_cast<char>((zonetool::iw9::TS_2D & 0xF) | (zonetool::iw9::IMG_CATEGORY_LOAD_FROM_FILE << 4));
			dump_img->levelCount = level_count;
			dump_img->pixels.residentData = dump_alloc.allocate_array<char>(compressed_bytes.size());
			std::memcpy(dump_img->pixels.residentData, compressed_bytes.data(), compressed_bytes.size());

			zonetool::iw9::gfx_image::dump(dump_img);
			add_csv_row("image", zonetool::iw9::xhash_name(dump_img->name));
			return true;
		};

		if (need_emissive && !dump_derived(emissive_img, DXGI_FORMAT_BC7_UNORM_SRGB, zonetool::iw9::GFX_PF_BC7_SRGB, emissive_res->name, true))
		{
			return {};
		}

		if (need_mask && !dump_derived(mask_img, DXGI_FORMAT_BC7_UNORM, zonetool::iw9::GFX_PF_BC7, mask_res->name, false))
		{
			return {};
		}

		return {emissive_res, mask_res};
	}

	namespace
	{
		using source_texels = std::array<const std::uint8_t*, 3>;
		using texel_remap = std::function<void(const source_texels& source, std::uint8_t* target)>;

		float srgb_to_linear(const float value)
		{
			return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
		}

		std::uint8_t to_byte(const float value)
		{
			return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
		}

		std::uint8_t linear_to_srgb(const float value)
		{
			return to_byte(value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f);
		}

		bool is_srgb(const GfxImage* asset)
		{
			return DirectX::IsSRGB(get_dxgi_format(asset->format));
		}

		std::array<float, 256> make_linear_table(const GfxImage* asset)
		{
			const auto srgb = is_srgb(asset);
			std::array<float, 256> table{};
			for (auto i = 0u; i < table.size(); i++)
			{
				const auto value = i / 255.0f;
				table[i] = srgb ? srgb_to_linear(value) : value * value;
			}

			return table;
		}

		GfxImage* find_loaded(const GfxImage* asset)
		{
			return asset && asset->name && asset->name[0] != '$' ? static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, asset->name)) : nullptr;
		}

		const GfxImage* find_shared_source(const GfxImage* asset)
		{
			const auto* loaded = find_loaded(asset);
			if (!loaded)
			{
				return nullptr;
			}

			std::lock_guard lock(image_state_mutex);
			const auto [entry, inserted] = shared_sources.try_emplace(loaded->name, loaded);
			if (!inserted || derived_pixels.contains(loaded->name))
			{
				return entry->second;
			}

			const auto pixels = get_image_pixels(loaded);
			if (!pixels)
			{
				return loaded;
			}

			const auto hash = std::hash<std::string>{}(*pixels);
			const auto [first, last] = sources_by_pixels.equal_range(hash);
			for (auto it = first; it != last; ++it)
			{
				const auto* other = it->second;
				if (other->width == loaded->width && other->height == loaded->height && other->format == loaded->format
					&& other->flags == loaded->flags && other->levelCount == loaded->levelCount && get_image_pixels(other) == pixels)
				{
					entry->second = other;
					return other;
				}
			}

			sources_by_pixels.emplace(hash, loaded);
			return loaded;
		}

		std::optional<DirectX::ScratchImage> read_level(const GfxImage* asset, const std::size_t width, const std::size_t height)
		{
			const auto pixels = read_pixels(asset);
			const auto format = get_dxgi_format(asset->format);
			if (!pixels || format == DXGI_FORMAT_UNKNOWN)
			{
				return {};
			}

			DirectX::Image level{};
			level.format = format;
			std::size_t offset{};
			for (auto i = 0u; i < std::max<std::uint32_t>(1, asset->levelCount); i++)
			{
				const auto level_width = std::max<std::size_t>(1, asset->width >> i);
				const auto level_height = std::max<std::size_t>(1, asset->height >> i);
				std::size_t row_pitch{};
				std::size_t slice_pitch{};
				if (FAILED(DirectX::ComputePitch(format, level_width, level_height, row_pitch, slice_pitch)) || offset + slice_pitch > pixels->size()
					|| (i && (level_width < width || level_height < height)))
				{
					break;
				}

				level.width = level_width;
				level.height = level_height;
				level.rowPitch = row_pitch;
				level.slicePitch = slice_pitch;
				level.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels->data())) + offset;
				offset += (slice_pitch + 15) & ~static_cast<std::size_t>(15);
			}

			if (!level.pixels)
			{
				return {};
			}

			const auto target_format = DirectX::IsSRGB(format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
			DirectX::ScratchImage result;
			const auto decoded = format == target_format ? result.InitializeFromImage(level)
				: DirectX::IsCompressed(format) ? DirectX::Decompress(level, target_format, result)
				: DirectX::Convert(level, target_format, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, result);
			if (FAILED(decoded) || !result.OverrideFormat(DXGI_FORMAT_R8G8B8A8_UNORM))
			{
				return {};
			}

			if (level.width != width || level.height != height)
			{
				DirectX::ScratchImage resized;
				if (FAILED(DirectX::Resize(*result.GetImage(0, 0, 0), width, height, DirectX::TEX_FILTER_LINEAR | DirectX::TEX_FILTER_FORCE_NON_WIC, resized)))
				{
					return {};
				}

				return resized;
			}

			return result;
		}

		std::array<std::uint8_t, 4> get_builtin_texel(const GfxImage* asset)
		{
			const std::string_view name = asset->name;
			return name == "$white" ? std::array<std::uint8_t, 4>{255, 255, 255, 255} : name == "$black" ? std::array<std::uint8_t, 4>{0, 0, 0, 255}
				: std::array<std::uint8_t, 4>{128, 128, 128, 128};
		}

		std::optional<std::string> compose_pixels(const std::string& name, const std::array<const GfxImage*, 3>& sources, const std::size_t width,
			const std::size_t height, const bool mips, const texel_remap& remap, const DirectX::TEX_FILTER_FLAGS filter)
		{
			std::array<std::optional<DirectX::ScratchImage>, 3> decoded;
			std::array<std::array<std::uint8_t, 4>, 3> builtin{};
			for (auto i = 0u; i < sources.size(); i++)
			{
				if (const auto* loaded = find_loaded(sources[i]))
				{
					decoded[i] = read_level(loaded, width, height);
					if (!decoded[i])
					{
						ZONETOOL_WARNING("Cannot read \"%s\" for image \"%s\"", loaded->name, name.data());
						return {};
					}
				}
				else if (sources[i])
				{
					builtin[i] = get_builtin_texel(sources[i]);
				}
			}

			DirectX::ScratchImage composed;
			if (FAILED(composed.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1)))
			{
				return {};
			}

			const auto& image = *composed.GetImage(0, 0, 0);
			const auto rows = std::views::iota(std::size_t{0}, height);
			std::for_each(std::execution::par, rows.begin(), rows.end(), [&](const std::size_t row)
			{
				for (std::size_t column = 0; column < width; column++)
				{
					source_texels texels{};
					for (auto i = 0u; i < sources.size(); i++)
					{
						texels[i] = decoded[i] ? decoded[i]->GetImage(0, 0, 0)->pixels + row * decoded[i]->GetImage(0, 0, 0)->rowPitch + column * 4
							: sources[i] ? builtin[i].data() : nullptr;
					}

					remap(texels, image.pixels + row * image.rowPitch + column * 4);
				}
			});

			DirectX::ScratchImage chain;
			if (mips && FAILED(DirectX::GenerateMipMaps(image, DirectX::TEX_FILTER_LINEAR | DirectX::TEX_FILTER_FORCE_NON_WIC | filter, 0, chain)))
			{
				ZONETOOL_WARNING("Cannot generate mips for image \"%s\"", name.data());
				return {};
			}

			const auto compressed = image_compress::compress(mips ? chain : composed, DXGI_FORMAT_BC7_UNORM, DirectX::TEX_COMPRESS_BC7_QUICK);
			if (!compressed)
			{
				ZONETOOL_WARNING("Cannot compress image \"%s\"", name.data());
				return {};
			}

			std::string result;
			for (std::size_t level = 0; level < compressed->GetMetadata().mipLevels; level++)
			{
				const auto* out = compressed->GetImage(level, 0, 0);
				result.append(reinterpret_cast<const char*>(out->pixels), out->slicePitch);
				result.resize((result.size() + 15) & ~static_cast<std::size_t>(15));
			}

			return result;
		}

		GfxImage* derive(const std::string& name, const std::array<const GfxImage*, 3>& sources, const bool srgb, const TextureSemantic semantic,
			const unsigned int scale_bias, const texel_remap& remap, const DirectX::TEX_FILTER_FLAGS filter = DirectX::TEX_FILTER_DEFAULT)
		{
			if (auto* existing = static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, name)))
			{
				return existing;
			}

			std::size_t width{};
			std::size_t height{};
			for (const auto* source : sources)
			{
				if (const auto* loaded = find_loaded(source))
				{
					const auto first_level = get_first_level(loaded);
					width = std::max<std::size_t>(width, std::max(1, loaded->width >> first_level));
					height = std::max<std::size_t>(height, std::max(1, loaded->height >> first_level));
				}
			}

			if (!width || !height)
			{
				return nullptr;
			}

			const auto mips = width % 4 == 0 && height % 4 == 0;
			auto* result = derived_memory.allocate<GfxImage>();
			result->name = derived_memory.duplicate_string(name);
			result->format = srgb ? GFX_PF_BC7_SRGB : GFX_PF_BC7;
			result->flags = static_cast<GfxImageFlags>(srgb ? IMG_DISK_FLAG_GAMMA_SRGB : 0);
			result->semanticSpecific.maxMipMap = scale_bias;
			result->width = static_cast<unsigned short>(width);
			result->height = static_cast<unsigned short>(height);
			result->depth = 1;
			result->numElements = 1;
			result->atlasInfo.atlasSize = {.rowCount = 1, .colCount = 1};
			result->semantic = semantic;
			result->category = IMG_CATEGORY_LOAD_FROM_FILE;
			result->levelCount = static_cast<unsigned char>(mips ? std::bit_width(std::max(width, height)) : 1);
			derived_pixels[name] = [=] { return compose_pixels(name, sources, width, height, mips, remap, filter); };
			db_add_asset(ASSET_TYPE_IMAGE, name, result);
			return result;
		}

		GfxImage* derive_gray(const GfxImage* asset, const char* suffix, const std::function<std::uint8_t(const std::uint8_t*)>& get_value,
			const DirectX::TEX_FILTER_FLAGS filter = DirectX::TEX_FILTER_DEFAULT)
		{
			const auto* loaded = find_shared_source(asset);
			return !loaded ? nullptr : derive(std::string(loaded->name) + suffix, {loaded}, false, TS_2D, 0,
				[get_value](const source_texels& source, std::uint8_t* target)
			{
				std::memset(target, get_value(source[0]), 4);
			}, filter);
		}

		float get_luminance(const std::array<float, 3>& color)
		{
			return color[0] * 0.2126f + color[1] * 0.7152f + color[2] * 0.0722f;
		}

		std::array<float, 3> get_octahedron_direction(const float u, const float v)
		{
			auto x = u * 2.0f - 1.0f;
			auto y = v * 2.0f - 1.0f;
			const auto z = 1.0f - std::abs(x) - std::abs(y);
			if (z < 0.0f)
			{
				const auto folded_x = (1.0f - std::abs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
				y = (1.0f - std::abs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
				x = folded_x;
			}

			return {x, y, z};
		}

		std::array<float, 4> sample_cube(const DirectX::ScratchImage& cube, const std::array<float, 3>& direction)
		{
			const auto [x, y, z] = direction;
			const auto abs_x = std::abs(x);
			const auto abs_y = std::abs(y);
			const auto abs_z = std::abs(z);
			std::size_t face{};
			float s{}, t{}, major{};
			if (abs_x >= abs_y && abs_x >= abs_z)
			{
				face = x > 0.0f ? 0 : 1;
				s = x > 0.0f ? -z : z;
				t = -y;
				major = abs_x;
			}
			else if (abs_y >= abs_z)
			{
				face = y > 0.0f ? 2 : 3;
				s = x;
				t = y > 0.0f ? z : -z;
				major = abs_y;
			}
			else
			{
				face = z > 0.0f ? 4 : 5;
				s = z > 0.0f ? x : -x;
				t = -y;
				major = abs_z;
			}

			const auto& image = *cube.GetImage(0, face, 0);
			const auto column = std::clamp((s / major + 1.0f) * 0.5f * image.width - 0.5f, 0.0f, static_cast<float>(image.width - 1));
			const auto row = std::clamp((t / major + 1.0f) * 0.5f * image.height - 0.5f, 0.0f, static_cast<float>(image.height - 1));
			const auto column_0 = static_cast<std::size_t>(column);
			const auto row_0 = static_cast<std::size_t>(row);
			const auto column_1 = std::min(column_0 + 1, image.width - 1);
			const auto row_1 = std::min(row_0 + 1, image.height - 1);
			const auto texel = [&](const std::size_t texel_column, const std::size_t texel_row)
			{
				return reinterpret_cast<const float*>(image.pixels + texel_row * image.rowPitch) + texel_column * 4;
			};

			std::array<float, 4> result{};
			for (auto channel = 0u; channel < result.size(); channel++)
			{
				const auto top = std::lerp(texel(column_0, row_0)[channel], texel(column_1, row_0)[channel], column - column_0);
				const auto bottom = std::lerp(texel(column_0, row_1)[channel], texel(column_1, row_1)[channel], column - column_0);
				result[channel] = std::lerp(top, bottom, row - row_0);
			}

			return result;
		}

		std::optional<DirectX::ScratchImage> decode_cube(const GfxImage* asset, const std::string_view pixels)
		{
			DirectX::ScratchImage result;
			if (FAILED(result.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, asset->width, asset->height, 1, 1)))
			{
				return {};
			}

			DirectX::Image source{};
			source.format = DirectX::MakeTypelessUNORM(DirectX::MakeTypeless(get_dxgi_format(asset->format)));
			source.format = DirectX::IsTypeless(source.format) || source.format == DXGI_FORMAT_UNKNOWN ? get_dxgi_format(asset->format) : source.format;
			source.width = asset->width;
			source.height = asset->height;
			if (FAILED(DirectX::ComputePitch(source.format, source.width, source.height, source.rowPitch, source.slicePitch)))
			{
				return {};
			}

			const auto face_size = (source.slicePitch + 15) & ~static_cast<std::size_t>(15);
			if (face_size * 6 > pixels.size())
			{
				return {};
			}

			const auto srgb = is_srgb(asset);
			for (auto face = 0u; face < 6; face++)
			{
				source.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(pixels.data())) + face * face_size;
				DirectX::ScratchImage decoded;
				const auto status = source.format == DXGI_FORMAT_R32G32B32A32_FLOAT ? decoded.InitializeFromImage(source)
					: DirectX::IsCompressed(source.format) ? DirectX::Decompress(source, DXGI_FORMAT_R32G32B32A32_FLOAT, decoded)
					: DirectX::Convert(source, DXGI_FORMAT_R32G32B32A32_FLOAT, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
				if (FAILED(status))
				{
					return {};
				}

				const auto* texels = reinterpret_cast<const float*>(decoded.GetPixels());
				auto* target = reinterpret_cast<float*>(result.GetImage(0, face, 0)->pixels);
				for (std::size_t i = 0; i < source.width * source.height * 4; i++)
				{
					target[i] = srgb && i % 4 != 3 ? srgb_to_linear(texels[i]) : texels[i];
				}
			}

			return result;
		}
	}

	GfxImage* derive_color(const GfxImage* asset)
	{
		auto* loaded = find_loaded(asset);
		if (!loaded || is_srgb(loaded))
		{
			return const_cast<GfxImage*>(asset);
		}

		return derive(asset->name + "_color"s, {asset}, true, TS_COLOR_MAP, 9, [linear = make_linear_table(loaded)](const source_texels& source, std::uint8_t* target)
		{
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(linear[source[0][channel]]);
			}

			target[3] = source[0][3];
		});
	}

	GfxImage* derive_color_specular(const GfxImage* color, const GfxImage* specular, const std::array<float, 3>& tint, const bool premultiply, const bool packed,
		const GfxImage* coverage)
	{
		auto* loaded = const_cast<GfxImage*>(find_shared_source(color));
		if (!loaded)
		{
			return const_cast<GfxImage*>(color);
		}

		const auto* loaded_specular = find_loaded(specular);
		const auto tinted = tint != std::array{1.0f, 1.0f, 1.0f};
		if (!loaded_specular && !tinted && !premultiply && packed && is_srgb(loaded))
		{
			loaded->semantic = TS_METALNESS_MAP;
			loaded->semanticSpecific.albedoMapScaleBias = 0xFF;
			return loaded;
		}

		auto name = std::string(loaded->name);
		name += tinted ? std::format("_tint_{:x}_{:x}_{:x}", std::lround(tint[0] * 255.0f), std::lround(tint[1] * 255.0f), std::lround(tint[2] * 255.0f)) : "";
		if (!loaded_specular)
		{
			const auto* loaded_coverage = premultiply && packed ? find_loaded(coverage) : nullptr;
			if (loaded_coverage)
			{
				return derive(std::format("{}_{}_cs_premultiplied", name, loaded_coverage->name), {color, coverage}, true, TS_METALNESS_MAP, 0xFF,
					[linear = make_linear_table(loaded), tint](const source_texels& source, std::uint8_t* target)
				{
					const auto alpha = source[1][0] / 255.0f;
					for (auto channel = 0u; channel < 3; channel++)
					{
						target[channel] = linear_to_srgb(linear[source[0][channel]] * tint[channel] * alpha);
					}

					target[3] = source[0][3];
				});
			}

			return derive(std::format("{}_cs{}{}", name, packed ? "" : "_d", premultiply ? "_premultiplied" : ""), {color}, true, TS_METALNESS_MAP, 0xFF,
				[linear = make_linear_table(loaded), tint, premultiply, packed](const source_texels& source, std::uint8_t* target)
			{
				const auto alpha = premultiply && !packed ? source[0][3] / 255.0f : 1.0f;
				for (auto channel = 0u; channel < 3; channel++)
				{
					target[channel] = linear_to_srgb(linear[source[0][channel]] * tint[channel] * alpha);
				}

				target[3] = packed ? source[0][3] : static_cast<std::uint8_t>(10);
			});
		}

		return derive(std::format("{}_{}_cs{}", name, loaded_specular->name, premultiply ? "_premultiplied" : ""), {color, specular}, true, TS_METALNESS_MAP, 0xFF,
			[linear = make_linear_table(loaded), linear_specular = make_linear_table(loaded_specular), tint, premultiply](const source_texels& source, std::uint8_t* target)
		{
			const auto coverage_scale = premultiply ? source[0][3] / 255.0f : 1.0f;
			std::array<float, 3> diffuse{}, reflectance{}, albedo{};
			for (auto channel = 0u; channel < 3; channel++)
			{
				diffuse[channel] = linear[source[0][channel]] * tint[channel] * coverage_scale;
				reflectance[channel] = linear_specular[source[1][channel]];
				albedo[channel] = std::max(diffuse[channel] + reflectance[channel] - 0.1f, 0.0f);
			}

			const auto reflectance_luminance = get_luminance(reflectance);
			const auto albedo_luminance = get_luminance(albedo);
			const auto metalness = reflectance_luminance > 0.1f && albedo_luminance > 0.0f ? std::min((reflectance_luminance - 0.1f) / albedo_luminance, 1.0f) : 0.0f;
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(metalness > 0.0f ? albedo[channel] : diffuse[channel]);
			}

			target[3] = to_byte(metalness > 0.0f ? 0.1f + 0.9f * metalness : reflectance_luminance);
		});
	}

	GfxImage* derive_foliage_transmission(const GfxImage* asset, const std::array<float, 3>& scale)
	{
		const auto* loaded = find_loaded(asset);
		if (!loaded)
		{
			return const_cast<GfxImage*>(asset);
		}

		const auto name = std::format("{}_trans_{:x}_{:x}_{:x}", loaded->name,
			std::lround(std::clamp(scale[0], 0.0f, 4.0f) * 64.0f),
			std::lround(std::clamp(scale[1], 0.0f, 4.0f) * 64.0f),
			std::lround(std::clamp(scale[2], 0.0f, 4.0f) * 64.0f));
		return derive(name, {asset}, true, TS_COLOR_MAP, 0, [linear = make_linear_table(loaded), scale](const source_texels& source, std::uint8_t* target)
		{
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(std::min(linear[source[0][channel]] * scale[channel], 1.0f));
			}

			target[3] = 255;
		});
	}

	GfxImage* derive_premultiplied(const GfxImage* asset)
	{
		const auto* loaded = find_shared_source(asset);
		if (!loaded)
		{
			return const_cast<GfxImage*>(asset);
		}

		return derive(loaded->name + "_premultiplied"s, {loaded}, true, TS_COLOR_MAP, 0, [linear = make_linear_table(loaded)](const source_texels& source, std::uint8_t* target)
		{
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(linear[source[0][channel]] * source[0][3] / 255.0f);
			}

			target[3] = source[0][3];
		});
	}

	GfxImage* derive_masked_emissive(const GfxImage* color, const GfxImage* mask)
	{
		const auto* loaded = find_loaded(color);
		const auto* loaded_mask = find_loaded(mask);
		if (!loaded || !loaded_mask)
		{
			return derive_color(loaded ? color : mask);
		}

		return derive(std::format("{}_{}_emissive", color->name, mask->name), {color, mask}, true, TS_COLOR_MAP, 0,
			[linear = make_linear_table(loaded), linear_mask = make_linear_table(loaded_mask)](const source_texels& source, std::uint8_t* target)
		{
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(linear[source[0][channel]] * linear_mask[source[1][channel]]);
			}

			target[3] = 255;
		});
	}

	GfxImage* derive_color_alpha(const GfxImage* color, const GfxImage* alpha)
	{
		const auto* loaded = find_loaded(color);
		if (!loaded || !find_loaded(alpha))
		{
			return const_cast<GfxImage*>(color);
		}

		return derive(std::format("{}_{}", color->name, alpha->name), {color, alpha}, true, TS_COLOR_MAP, 0,
			[linear = make_linear_table(loaded)](const source_texels& source, std::uint8_t* target)
		{
			for (auto channel = 0u; channel < 3; channel++)
			{
				target[channel] = linear_to_srgb(linear[source[0][channel]]);
			}

			target[3] = source[1][0];
		});
	}

	GfxImage* derive_opacity(const GfxImage* asset, const bool cutout)
	{
		return derive_gray(asset, cutout ? "_opacity_cutout" : "_opacity", [](const std::uint8_t* source) { return source[3]; },
			cutout ? DirectX::TEX_FILTER_SRGB : DirectX::TEX_FILTER_DEFAULT);
	}

	GfxImage* derive_packed_alpha(const GfxImage* asset, const bool cutout)
	{
		return derive_gray(asset, cutout ? "_alpha_cutout" : "_alpha", [](const std::uint8_t* source) { return source[1] ? source[0] : std::uint8_t{}; },
			cutout ? DirectX::TEX_FILTER_SRGB : DirectX::TEX_FILTER_DEFAULT);
	}

	GfxImage* derive_transmission(const GfxImage* asset, const std::size_t channel)
	{
		return derive_gray(asset, channel == 3 ? "_alpha_transmission" : "_transmission",
			[channel](const std::uint8_t* source) { return static_cast<std::uint8_t>(255 - source[channel]); });
	}

	GfxImage* derive_reveal_mask(const GfxImage* coverage, const GfxImage* reveal)
	{
		if (!find_loaded(coverage) || !find_loaded(reveal))
		{
			return derive_opacity(coverage);
		}

		return derive(std::format("{}_{}_mask", coverage->name, reveal->name), {coverage, reveal}, false, TS_2D, 0, [](const source_texels& source, std::uint8_t* target)
		{
			target[0] = source[0][3];
			target[1] = source[1][0];
			target[2] = 255;
			target[3] = 255;
		});
	}

	GfxImage* derive_packed_normal(const GfxImage* asset, const bool has_occlusion)
	{
		const auto* loaded = find_shared_source(asset);
		return !loaded ? nullptr : derive(loaded->name + (has_occlusion ? "_nog"s : "_ng"s), {loaded}, false, TS_NORMAL_OCCLUSION_GLOSS_MAP, 0xFF00FF,
			[has_occlusion](const source_texels& source, std::uint8_t* target)
		{
			std::memcpy(target, source[0], 4);
			target[2] = has_occlusion ? static_cast<std::uint8_t>((source[0][2] * source[0][2] + 127) / 255) : 255;
		});
	}

	GfxImage* derive_normal(const GfxImage* normal, const GfxImage* specular, const GfxImage* occlusion)
	{
		std::string name;
		for (const auto* source : {normal, specular, occlusion})
		{
			name += source ? std::string(source->name[0] == '$' ? source->name + 1 : source->name) + "_" : "";
		}

		return derive(name + "ng", {normal, specular, occlusion}, false, TS_NORMAL_OCCLUSION_GLOSS_MAP, 0xFF00FF, [](const source_texels& source, std::uint8_t* target)
		{
			target[0] = source[1] ? source[1][3] : 0;
			target[1] = source[0] ? source[0][1] : 128;
			target[2] = source[2] ? static_cast<std::uint8_t>((source[2][0] * source[2][0] + 127) / 255) : 255;
			target[3] = source[0] ? source[0][3] : 128;
		});
	}

	bool convert_cube_sky(GfxImage* asset, const std::array<std::array<float, 4>, 3>& axis, const std::array<float, 4>& scale)
	{
		if ((asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_CUBE)
		{
			return false;
		}

		const auto source = *asset;
		const auto size = std::min<std::size_t>(2048, source.width * 2);
		derived_pixels[asset->name] = [=]() -> std::optional<std::string>
		{
			const auto pixels = get_image_pixels(&source);
			const auto cube = pixels ? decode_cube(&source, *pixels) : std::nullopt;
			DirectX::ScratchImage octahedron;
			if (!cube || FAILED(octahedron.Initialize2D(DXGI_FORMAT_R32G32B32A32_FLOAT, size, size, 1, 1)))
			{
				return {};
			}

			auto* texel = reinterpret_cast<float*>(octahedron.GetPixels());
			for (std::size_t row = 0; row < size; row++)
			{
				for (std::size_t column = 0; column < size; column++, texel += 4)
				{
					const auto direction = get_octahedron_direction((column + 0.5f) / size, (row + 0.5f) / size);
					std::array<float, 3> rotated{};
					for (auto i = 0u; i < rotated.size(); i++)
					{
						rotated[i] = direction[0] * axis[i][0] + direction[1] * axis[i][1] + direction[2] * axis[i][2];
					}

					const auto color = sample_cube(*cube, rotated);
					for (auto channel = 0u; channel < 3; channel++)
					{
						texel[channel] = std::max(color[channel] * scale[channel], 0.0f);
					}

					texel[3] = 1.0f;
				}
			}

			const auto compressed = image_compress::compress(octahedron, DXGI_FORMAT_BC6H_UF16, DirectX::TEX_COMPRESS_DEFAULT);
			return compressed ? std::string(reinterpret_cast<const char*>(compressed->GetPixels()), compressed->GetPixelsSize()) : std::optional<std::string>{};
		};

		asset->format = GFX_PF_BC6H;
		asset->flags = static_cast<GfxImageFlags>(IMG_DISK_FLAG_NOPICMIP | IMG_DISK_FLAG_NOMIPMAPS | IMG_DISK_FLAG_CLAMP_U | IMG_DISK_FLAG_CLAMP_V);
		asset->width = static_cast<unsigned short>(size);
		asset->height = static_cast<unsigned short>(size);
		asset->numElements = 1;
		asset->levelCount = 1;
		asset->semantic = TS_FUNCTION;
		return true;
	}

	void reset()
	{
		std::lock_guard lock(image_state_mutex);
		dumped_images.clear();
		remapped_sky_images.clear();
		average_colors.clear();
		derived_pixels.clear();
		derived_memory.clear();
		shared_sources.clear();
		sources_by_pixels.clear();
		terrain_combined_maps.clear();
		terrain_maps_cached = false;
	}
}
