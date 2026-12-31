#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"

#include <formats/images/image_compress.hpp>
#include <formats/archives/xpak.hpp>
#include <io/game_files.hpp>
#include <jup/xpak.hpp>
#include <utils/io.hpp>

namespace zonetool::jup::converter::t10::gfximage
{
	namespace target = zonetool::t10;

	std::optional<target::GfxPixelFormat> convert_format(const unsigned char format)
	{
		switch (format)
		{
		case GFX_PF_INVALID: return target::GFX_PF_INVALID;
		case GFX_PF_R8: return target::GFX_PF_R8;
		case GFX_PF_A8: return target::GFX_PF_A8;
		case GFX_PF_L8: return target::GFX_PF_L8;
		case GFX_PF_R8G8: return target::GFX_PF_R8G8;
		case GFX_PF_L8A8: return target::GFX_PF_L8A8;
		case GFX_PF_R8G8B8A8: return target::GFX_PF_R8G8B8A8;
		case GFX_PF_R8G8B8A8_SRGB: return target::GFX_PF_R8G8B8A8_SRGB;
		case GFX_PF_R8_SNORM: return target::GFX_PF_R8_SNORM;
		case GFX_PF_R8G8_SNORM: return target::GFX_PF_R8G8_SNORM;
		case GFX_PF_R16: return target::GFX_PF_R16;
		case GFX_PF_R16G16: return target::GFX_PF_R16G16;
		case GFX_PF_R16G16B16A16: return target::GFX_PF_R16G16B16A16;
		case GFX_PF_R16_SNORM: return target::GFX_PF_R16_SNORM;
		case GFX_PF_R16G16_SNORM: return target::GFX_PF_R16G16_SNORM;
		case GFX_PF_R16G16B16A16_SNORM: return target::GFX_PF_R16G16B16A16_SNORM;
		case GFX_PF_R16F: return target::GFX_PF_R16F;
		case GFX_PF_R16G16F: return target::GFX_PF_R16G16F;
		case GFX_PF_R16G16B16A16F: return target::GFX_PF_R16G16B16A16F;
		case GFX_PF_R32F: return target::GFX_PF_R32F;
		case GFX_PF_R32G32F: return target::GFX_PF_R32G32F;
		case GFX_PF_R32G32B32A32F: return target::GFX_PF_R32G32B32A32F;
		case GFX_PF_R8_UINT: return target::GFX_PF_R8_UINT;
		case GFX_PF_R16_UINT: return target::GFX_PF_R16_UINT;
		case GFX_PF_R32_UINT: return target::GFX_PF_R32_UINT;
		case GFX_PF_R32G32_UINT: return target::GFX_PF_R32G32_UINT;
		case GFX_PF_R32G32B32A32_UINT: return target::GFX_PF_R32G32B32A32_UINT;
		case GFX_PF_R10G10B10A2_UINT: return target::GFX_PF_R10G10B10A2_UINT;
		case GFX_PF_R5G6B5: return target::GFX_PF_R5G6B5;
		case GFX_PF_R4G4B4A4: return target::GFX_PF_R4G4B4A4;
		case GFX_PF_R10G10B10A2: return target::GFX_PF_R10G10B10A2;
		case GFX_PF_R9G9B9E5_SHAREDEXP: return target::GFX_PF_R9G9B9E5_SHAREDEXP;
		case GFX_PF_R11G11B10F: return target::GFX_PF_R11G11B10F;
		case GFX_PF_BC1: return target::GFX_PF_BC1;
		case GFX_PF_BC1_SRGB: return target::GFX_PF_BC1_SRGB;
		case GFX_PF_BC2: return target::GFX_PF_BC2;
		case GFX_PF_BC2_SRGB: return target::GFX_PF_BC2_SRGB;
		case GFX_PF_BC3: return target::GFX_PF_BC3;
		case GFX_PF_BC3_SRGB: return target::GFX_PF_BC3_SRGB;
		case GFX_PF_BC4: return target::GFX_PF_BC4;
		case GFX_PF_BC5: return target::GFX_PF_BC5;
		case GFX_PF_BC5S: return target::GFX_PF_BC5S;
		case GFX_PF_BC6H: return target::GFX_PF_BC6H;
		case GFX_PF_BC6HS: return target::GFX_PF_BC6HS;
		case GFX_PF_BC7: return target::GFX_PF_BC7;
		case GFX_PF_BC7_SRGB: return target::GFX_PF_BC7_SRGB;
		case GFX_PF_R8G8B8A8_SNORM: return target::GFX_PF_R8G8B8A8_SNORM;
		default: return {};
		}
	}

	namespace
	{
		std::mutex dumped_images_mutex;
		std::unordered_set<std::uint64_t> dumped_images;
		std::set<std::uint64_t> streamed_images;
		std::mutex written_xpak_mutex;
		std::unordered_set<std::uint64_t> written_xpak_keys;

		bool write_stream_part(const std::uint64_t key, const stream_reader& read)
		{
			{
				std::lock_guard lock(written_xpak_mutex);
				if (written_xpak_keys.contains(key))
				{
					return true;
				}
			}

			const auto rel = zonetool::xpak::get_entry_name(key);
			const auto path = filesystem::get_dump_path() + rel;
			if (utils::io::file_exists(path))
			{
				std::lock_guard lock(written_xpak_mutex);
				written_xpak_keys.emplace(key);
				return true;
			}

			if (const auto& passthrough = game_files::get_passthrough_xpak_folder(); !passthrough.empty())
			{
				const auto src = passthrough / rel;
				if (utils::io::file_exists(src.string()) && utils::io::hardlink_or_copy(src, path))
				{
					std::lock_guard lock(written_xpak_mutex);
					written_xpak_keys.emplace(key);
					return true;
				}
			}

			const auto data = read(key);
			if (!data)
			{
				return false;
			}

			if (!utils::io::write_file_bytes(path, data->data(), data->size()))
			{
				ZONETOOL_WARNING("Cannot write \"%s\"", path.data());
			}

			std::lock_guard lock(written_xpak_mutex);
			written_xpak_keys.emplace(key);
			return true;
		}

		DXGI_FORMAT get_mask_format(const unsigned char format)
		{
			switch (format)
			{
			case GFX_PF_R8G8B8A8: return DXGI_FORMAT_R8G8B8A8_UNORM;
			case GFX_PF_R8G8B8A8_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
			case GFX_PF_BC1: return DXGI_FORMAT_BC1_UNORM;
			case GFX_PF_BC1_SRGB: return DXGI_FORMAT_BC1_UNORM_SRGB;
			case GFX_PF_BC3: return DXGI_FORMAT_BC3_UNORM;
			case GFX_PF_BC3_SRGB: return DXGI_FORMAT_BC3_UNORM_SRGB;
			case GFX_PF_BC4: return DXGI_FORMAT_BC4_UNORM;
			case GFX_PF_BC5: return DXGI_FORMAT_BC5_UNORM;
			case GFX_PF_BC7: return DXGI_FORMAT_BC7_UNORM;
			case GFX_PF_BC7_SRGB: return DXGI_FORMAT_BC7_UNORM_SRGB;
			default: return DXGI_FORMAT_UNKNOWN;
			}
		}

		std::optional<DirectX::ScratchImage> decode_mask_level(std::string& data, const std::size_t width, const std::size_t height, const DXGI_FORMAT format)
		{
			DirectX::Image image{};
			image.width = width;
			image.height = height;
			image.format = format;
			if (FAILED(DirectX::ComputePitch(format, width, height, image.rowPitch, image.slicePitch)) || data.size() < image.slicePitch)
			{
				return {};
			}

			image.pixels = reinterpret_cast<std::uint8_t*>(data.data());
			const auto is_srgb = DirectX::IsSRGB(format);
			DirectX::ScratchImage result;
			if (FAILED(DirectX::IsCompressed(format)
				? DirectX::Decompress(image, is_srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM, result)
				: result.InitializeFromImage(image)))
			{
				return {};
			}

			if (!is_srgb)
			{
				return result;
			}

			DirectX::ScratchImage linear;
			if (FAILED(DirectX::Convert(*result.GetImages(), DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_FORCE_NON_WIC,
				DirectX::TEX_THRESHOLD_DEFAULT, linear)))
			{
				return {};
			}

			return linear;
		}

		void dump_resident_mask(target::GfxImage& image, const DirectX::ScratchImage& levels)
		{
			std::string pixels;
			for (auto level = 0u; level < levels.GetImageCount(); level++)
			{
				const auto& source = levels.GetImages()[level];
				pixels.append(reinterpret_cast<const char*>(source.pixels), source.slicePitch);
				pixels.resize((pixels.size() + 15) & ~static_cast<std::size_t>(15));
			}

			image.flags = target::IMG_FLAG_MAPTYPE_2D;
			image.format = static_cast<unsigned char>(target::GFX_PF_BC4);
			image.width = static_cast<unsigned short>(levels.GetMetadata().width);
			image.height = static_cast<unsigned short>(levels.GetMetadata().height);
			image.depth = 1;
			image.numElements = 1;
			image.levelCount = static_cast<unsigned char>(levels.GetImageCount());
			image.totalSize = static_cast<unsigned int>(pixels.size());
			image.streamedPartCount = 0;
			image.streams = nullptr;
			image.pixels.residentData = pixels.data();
			target::gfx_image::dump(&image);
			{
				std::lock_guard lock(dumped_images_mutex);
				dumped_images.emplace(image.name.value);
			}
			add_csv_row(target::type_to_string(target::ASSET_TYPE_IMAGE), target::get_asset_name(target::ASSET_TYPE_IMAGE, &image));
		}
	}

	std::optional<DirectX::ScratchImage> decode_mask(const GfxImage* asset, const std::size_t max_size)
	{
		const auto format = get_mask_format(asset->format);
		if (format == DXGI_FORMAT_UNKNOWN)
		{
			return {};
		}

		if (!(asset->flags & IMG_FLAG_STREAMED))
		{
			auto data = asset->pixels.residentData ? std::string(asset->pixels.residentData, asset->totalSize) : std::string{};
			return decode_mask_level(data, asset->width, asset->height, format);
		}

		for (auto i = asset->streams ? asset->streamedPartCount & 0xF : 0; i > 0; i--)
		{
			const auto& stream = asset->streams[i - 1];
			if (stream.width > max_size || stream.height > max_size)
			{
				continue;
			}

			if (auto data = zonetool::jup::xpak::read(stream.key))
			{
				if (auto level = decode_mask_level(*data, stream.width, stream.height, format))
				{
					return level;
				}
			}
		}

		return {};
	}

	std::uint64_t get_channel_name(const std::uint64_t image, const unsigned int channel)
	{
		return target::xhash(std::format("hash_{:016x}_channel{}", image, channel)).value;
	}

	bool dump_channel(const GfxImage* asset, const unsigned int channel)
	{
		const auto source = decode_mask(asset, 512);
		if (!source)
		{
			return false;
		}

		const auto& rgba = *source->GetImages();
		DirectX::ScratchImage mask;
		const auto width = std::max<std::size_t>(4, rgba.width);
		const auto height = std::max<std::size_t>(4, rgba.height);
		if (FAILED(mask.Initialize2D(DXGI_FORMAT_R8_UNORM, width, height, 1, 1)))
		{
			return false;
		}

		const auto& red = *mask.GetImages();
		for (std::size_t y = 0; y < height; y++)
		{
			for (std::size_t x = 0; x < width; x++)
			{
				red.pixels[y * red.rowPitch + x] = rgba.pixels[(y % rgba.height) * rgba.rowPitch + (x % rgba.width) * 4 + channel];
			}
		}

		const auto level_count = std::max(1, std::bit_width(std::min(width, height)) - 2);
		DirectX::ScratchImage levels;
		if (level_count > 1 && FAILED(DirectX::GenerateMipMaps(red, DirectX::TEX_FILTER_BOX | DirectX::TEX_FILTER_FORCE_NON_WIC, level_count, levels)))
		{
			return false;
		}

		const auto compressed = image_compress::compress(level_count > 1 ? levels : mask, DXGI_FORMAT_BC4_UNORM, DirectX::TEX_COMPRESS_DEFAULT);
		if (!compressed)
		{
			return false;
		}

		static_assert(sizeof(target::GfxImage) == sizeof(GfxImage));
		target::GfxImage image;
		std::memcpy(&image, asset, sizeof(image));
		image.name.value = get_channel_name(asset->name.value & 0x7FFFFFFFFFFFFFFFull, channel);
		dump_resident_mask(image, *compressed);
		return true;
	}

	void dump_white_channel(const std::uint64_t name)
	{
		std::array<std::uint8_t, 8> block{0xFF, 0xFF};
		DirectX::ScratchImage white;
		if (FAILED(white.Initialize2D(DXGI_FORMAT_BC4_UNORM, 4, 4, 1, 1)))
		{
			return;
		}

		std::memcpy(white.GetPixels(), block.data(), block.size());
		target::GfxImage image{};
		image.name.value = name;
		dump_resident_mask(image, white);
	}

	void trim_to_present_streams(target::GfxImage& image, const std::string& name, const stream_reader& read)
	{
		const auto part_count = static_cast<unsigned int>(image.streamedPartCount & 0xF);
		auto present = 0u;
		while (present < part_count && image.streams[present].key && write_stream_part(image.streams[present].key, read))
		{
			present++;
		}

		if (present == part_count)
		{
			return;
		}

		if (!present)
		{
			ZONETOOL_WARNING("image \"%s\": no stream part is on disk", name.data());
			return;
		}

		const auto& last = image.streams[present - 1];
		ZONETOOL_WARNING("image \"%s\": %u of %u stream parts are on disk, the image is reduced to %ux%u", name.data(), present, part_count,
			static_cast<unsigned int>(last.width), static_cast<unsigned int>(last.height));
		image.width = static_cast<unsigned short>(last.width);
		image.height = static_cast<unsigned short>(last.height);
		image.totalSize = static_cast<unsigned int>(last.pixelSize);
		image.levelCount = static_cast<unsigned char>(last.levelCount);
		image.streamedPartCount = static_cast<unsigned char>((image.streamedPartCount & 0xF0) | present);
	}

	void dump(GfxImage* asset)
	{
		const auto name = get_asset_name(ASSET_TYPE_IMAGE, asset);
		const auto format = convert_format(asset->format);
		if (!format)
		{
			ZONETOOL_WARNING("image \"%s\": pixel format %u has no T10 format", name.data(), asset->format);
			return;
		}

		static_assert(sizeof(target::GfxImage) == sizeof(GfxImage));
		target::GfxImage converted;
		std::memcpy(&converted, asset, sizeof(converted));
		converted.format = static_cast<unsigned char>(*format);

		if ((asset->flags & IMG_FLAG_STREAMED) && asset->streams)
		{
			trim_to_present_streams(converted, name, zonetool::jup::xpak::read);
		}

		target::gfx_image::dump(&converted);
		{
			std::lock_guard lock(dumped_images_mutex);
			dumped_images.emplace(asset->name.value & 0x7FFFFFFFFFFFFFFFull);
		}
		add_streamed_image(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_IMAGE), target::get_asset_name(target::ASSET_TYPE_IMAGE, &converted));
	}

	bool is_dumped(const std::uint64_t name)
	{
		std::lock_guard lock(dumped_images_mutex);
		return dumped_images.contains(name & 0x7FFFFFFFFFFFFFFFull);
	}

	void add_streamed_image(const target::GfxImage& image)
	{
		if (image.streamedPartCount & 0xF)
		{
			std::lock_guard lock(dumped_images_mutex);
			streamed_images.emplace(bare_hash(image.name.value));
		}
	}

	std::set<std::uint64_t> get_streamed_images()
	{
		std::lock_guard lock(dumped_images_mutex);
		return streamed_images;
	}

	void reset()
	{
		{
			std::lock_guard lock(dumped_images_mutex);
			dumped_images.clear();
			streamed_images.clear();
		}
		{
			std::lock_guard lock(written_xpak_mutex);
			written_xpak_keys.clear();
		}
	}
}
