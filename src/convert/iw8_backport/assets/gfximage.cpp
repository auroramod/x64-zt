#include <std_include.hpp>
#include "../include.hpp"
#include "gfximage.hpp"
#include "material.hpp"

#include <DirectXTex.h>
#include <formats/images/image_compress.hpp>
#include <utils/flags.hpp>

namespace zonetool::iw8::converter::backport::gfximage
{
	namespace
	{
		std::size_t get_max_image_size()
		{
			static const auto size = std::stoull(utils::flags::get_flag("max_image_size").value_or("0"));
			return size;
		}

		std::optional<int> get_resident_stream(const GfxImage* asset)
		{
			std::optional<int> result;
			for (auto i = 0; i < static_cast<int>(std::size(asset->streams)); i++)
			{
				const auto& stream = asset->streams[i];
				if (!stream.xpakEntry.key)
				{
					continue;
				}

				const auto max_size = get_max_image_size();
				if (!result || !max_size || std::max<std::size_t>(stream.width, stream.height) <= max_size)
				{
					result = i;
				}
			}

			return result;
		}

		std::optional<std::string> read_stream_pixels(const GfxImage* asset, const int stream)
		{
			std::string pixels;
			for (auto i = stream; i >= 0; i--)
			{
				if (!asset->streams[i].xpakEntry.key)
				{
					continue;
				}

				const auto part = get_image_stream_pixels(asset, i);
				if (!part)
				{
					return {};
				}

				pixels.append(*part);
			}

			if (pixels.size() != asset->streams[stream].pixelSize)
			{
				return {};
			}

			return pixels;
		}

		void make_resident(GfxImage* image, char* pixels, const unsigned int size, const unsigned short width, const unsigned short height,
			const unsigned char level_count)
		{
			image->flags = static_cast<GfxImageFlags>(image->flags & ~IMG_DISK_FLAG_STREAMED);
			image->totalSize = size;
			image->width = width;
			image->height = height;
			image->levelCount = level_count;
			image->streamedPartCount = 0;
			std::memset(image->streams, 0, sizeof(image->streams));
			image->fallback = nullptr;
			image->pixels.residentData = pixels;
		}

		bool is_ocean_normal_atlas(const std::string_view name)
		{
			static std::string cached_zone;
			static std::unordered_set<std::string> cached_names;

			const auto zone = filesystem::get_fastfile();
			if (zone != cached_zone)
			{
				cached_zone = zone;
				cached_names.clear();
				if (!zone.empty())
				{
					for_each_zone_asset("techsets_"s + zone, ASSET_TYPE_MATERIAL, [](void* header)
					{
						if (const auto* atlas_name = material::ocean_normal_atlas(static_cast<const Material*>(header)))
						{
							cached_names.emplace(atlas_name);
						}
					});
				}
			}

			return cached_names.contains(std::string(name));
		}

		bool try_dump_ocean_normal_atlas(GfxImage* asset)
		{
			if ((asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_ARRAY || !asset->name || !is_ocean_normal_atlas(asset->name))
			{
				return false;
			}

			const auto dxgi_fmt = zonetool::iw8::get_dxgi_format(asset->format);
			if (dxgi_fmt == DXGI_FORMAT_UNKNOWN)
			{
				return false;
			}

			const auto pixels = zonetool::iw8::get_image_pixels(asset);
			if (!pixels)
			{
				ZONETOOL_WARNING("Image \"%s\": missing pixels for ocean normal atlas conversion", asset->name);
				return false;
			}

			const auto tight = zonetool::iw8::remove_level_padding(asset, *pixels, 0, std::max<std::uint32_t>(1, asset->levelCount));
			if (!tight)
			{
				ZONETOOL_WARNING("Image \"%s\": level padding mismatch for ocean normal atlas conversion", asset->name);
				return false;
			}

			std::size_t row_pitch{};
			std::size_t slice_pitch{};
			if (FAILED(DirectX::ComputePitch(dxgi_fmt, asset->width, asset->height, row_pitch, slice_pitch)) || tight->size() < slice_pitch)
			{
				return false;
			}

			std::string mip0_bytes(tight->data(), slice_pitch);
			const DirectX::Image mip0{asset->width, asset->height, dxgi_fmt, row_pitch, slice_pitch, reinterpret_cast<std::uint8_t*>(mip0_bytes.data())};

			DirectX::ScratchImage decoded;
			const auto decode_hr = DirectX::IsCompressed(dxgi_fmt)
				? DirectX::Decompress(mip0, DXGI_FORMAT_R8G8B8A8_UNORM, decoded)
				: DirectX::Convert(mip0, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_FORCE_NON_WIC, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
			if (FAILED(decode_hr) || !decoded.GetImage(0, 0, 0))
			{
				ZONETOOL_WARNING("Image \"%s\": failed to decode ocean normal atlas slice 0", asset->name);
				return false;
			}

			const auto* decoded_img = decoded.GetImage(0, 0, 0);
			for (std::size_t y = 0; y < decoded_img->height; ++y)
			{
				auto* row = decoded_img->pixels + y * decoded_img->rowPitch;
				for (std::size_t x = 0; x < decoded_img->width; ++x)
				{
					row[x * 4 + 2] = 0xFF;
				}
			}

			DirectX::ScratchImage mip_chain;
			if (FAILED(DirectX::GenerateMipMaps(*decoded_img, DirectX::TEX_FILTER_BOX | DirectX::TEX_FILTER_WRAP | DirectX::TEX_FILTER_FORCE_NON_WIC, 0, mip_chain)))
			{
				ZONETOOL_WARNING("Image \"%s\": failed to generate mipmaps for ocean normal atlas", asset->name);
				return false;
			}

			const auto compressed = image_compress::compress(mip_chain, DXGI_FORMAT_BC7_UNORM, DirectX::TEX_COMPRESS_DEFAULT);
			if (!compressed)
			{
				ZONETOOL_WARNING("Image \"%s\": failed to compress ocean normal atlas to BC7", asset->name);
				return false;
			}

			std::string packed;
			const auto mip_count = compressed->GetMetadata().mipLevels;
			for (std::size_t level = 0; level < mip_count; ++level)
			{
				const auto* img = compressed->GetImage(level, 0, 0);
				if (!img)
				{
					return false;
				}
				packed.append(reinterpret_cast<const char*>(img->pixels), img->slicePitch);
				const auto padded = (img->slicePitch + 15) & ~static_cast<std::size_t>(15);
				if (padded > img->slicePitch)
				{
					packed.append(padded - img->slicePitch, '\0');
				}
			}

			auto converted = *asset;
			converted.format = GFX_PF_BC7;
			converted.flags = static_cast<GfxImageFlags>((asset->flags & ~(IMG_DISK_FLAG_STREAMED | IMG_DISK_FLAG_MAPTYPE_MASK)) | IMG_DISK_FLAG_NORMAL_OCCLUSON_GLOSS);
			converted.depth = 1;
			converted.numElements = 1;
			converted.atlasInfo.atlasSize = {1, 1};
			converted.semantic = TS_NORMAL_OCCLUSION_GLOSS_MAP;
			converted.semanticSpecific.normalMapScaleBias = 0;
			make_resident(&converted, packed.data(), static_cast<unsigned int>(packed.size()), asset->width, asset->height, static_cast<unsigned char>(mip_count));

			ZONETOOL_INFO("Image \"%s\": converted ocean normal atlas slice 0 to %ux%u 2D BC7 with AO=1", asset->name, converted.width, converted.height);
			zonetool::iw8::gfx_image::dump(&converted);
			return true;
		}
	}

	void dump(GfxImage* asset)
	{
		if (try_dump_ocean_normal_atlas(asset))
		{
			return;
		}

		const auto map_type = asset->flags & IMG_DISK_FLAG_MAPTYPE_MASK;
		if (!(asset->flags & IMG_DISK_FLAG_STREAMED))
		{
			zonetool::iw8::gfx_image::dump(asset);
			return;
		}

		if (get_image_item_count(asset) != 1 || map_type == IMG_DISK_FLAG_MAPTYPE_3D)
		{
			ZONETOOL_WARNING("Image \"%s\" stays streamed, only 2D images become resident", asset->name);
			zonetool::iw8::gfx_image::dump(asset);
			return;
		}

		auto converted = *asset;
		std::optional<std::string> pixels;
		if (const auto stream = get_resident_stream(asset))
		{
			pixels = read_stream_pixels(asset, *stream);
			if (pixels)
			{
				const auto& data = asset->streams[*stream];
				make_resident(&converted, pixels->data(), data.pixelSize, data.width, data.height, static_cast<unsigned char>(data.levelCount));
			}
		}

		if (!pixels && asset->fallback && asset->fallback->pixels)
		{
			const auto& fallback = *asset->fallback;
			make_resident(&converted, fallback.pixels, fallback.size, fallback.width, fallback.height, 1);
			ZONETOOL_WARNING("Image \"%s\" has no streamed pixels, it uses its %ux%u fallback", asset->name, fallback.width, fallback.height);
		}
		else if (!pixels)
		{
			ZONETOOL_WARNING("Image \"%s\" has no streamed pixels and stays streamed", asset->name);
		}

		zonetool::iw8::gfx_image::dump(&converted);
	}
}
