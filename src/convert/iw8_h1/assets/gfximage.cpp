#include <std_include.hpp>

#include "gfximage.hpp"

#include <iw8/assets/gfximage.hpp>
#include <utils/io.hpp>

#include <DirectXTex.h>

namespace zonetool::iw8::converter::h1::gfximage
{
	namespace
	{
		namespace target = zonetool::h1;

		const GfxImage* find_image(const GfxImage* handle)
		{
			const auto* image = static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, handle->name));
			return image ? image : handle;
		}

		std::string get_name(const GfxImage* image)
		{
			auto name = "iw8_"s + image->name;
			std::ranges::replace_if(name, [](const char c) { return !std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-'; }, '_');
			return name;
		}

		DXGI_FORMAT get_h1_format(const DXGI_FORMAT format)
		{
			switch (format) // Image_GetCardMemoryAmountForMipLevel (0x1405DCDA0) has no size for the other formats
			{
			case DXGI_FORMAT_BC1_UNORM_SRGB:
				return DXGI_FORMAT_BC1_UNORM;
			case DXGI_FORMAT_BC2_UNORM_SRGB:
				return DXGI_FORMAT_BC2_UNORM;
			case DXGI_FORMAT_BC3_UNORM_SRGB:
				return DXGI_FORMAT_BC3_UNORM;
			case DXGI_FORMAT_BC7_UNORM_SRGB:
				return DXGI_FORMAT_BC7_UNORM;
			case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
				return DXGI_FORMAT_R8G8B8A8_UNORM;
			case DXGI_FORMAT_BC1_UNORM:
			case DXGI_FORMAT_BC2_UNORM:
			case DXGI_FORMAT_BC3_UNORM:
			case DXGI_FORMAT_BC4_UNORM:
			case DXGI_FORMAT_BC5_UNORM:
			case DXGI_FORMAT_BC5_SNORM:
			case DXGI_FORMAT_BC6H_UF16:
			case DXGI_FORMAT_BC6H_SF16:
			case DXGI_FORMAT_BC7_UNORM:
			case DXGI_FORMAT_R8G8B8A8_UNORM:
			case DXGI_FORMAT_R8_UNORM:
			case DXGI_FORMAT_R8G8_UNORM:
			case DXGI_FORMAT_R16G16B16A16_FLOAT:
				return format;
			default:
				throw std::runtime_error(std::format("H1 cannot create the image format {}", static_cast<int>(format)));
			}
		}

		std::string read_levels(const GfxImage* image)
		{
			const auto read = [&](const std::optional<std::string>& pixels, const std::uint32_t first_level, const std::uint32_t level_count)
			{
				auto tight = pixels ? remove_level_padding(image, *pixels, first_level, level_count) : std::nullopt;
				if (!tight)
				{
					throw std::runtime_error(std::format("cannot read the pixels of image \"{}\"", image->name));
				}

				return *tight;
			};

			if (!(image->flags & IMG_DISK_FLAG_STREAMED))
			{
				return read(get_image_pixels(image), 0, image->levelCount);
			}

			std::string result;
			for (auto i = 0; i < static_cast<int>(std::size(image->streams)) && image->streams[i].xpakEntry.key; i++)
			{
				const auto smaller_levels = i ? image->streams[i - 1].levelCount : 0u;
				result.insert(0, read(get_image_stream_pixels(image, i), image->levelCount - image->streams[i].levelCount, image->streams[i].levelCount - smaller_levels));
			}

			return result;
		}

		void dump_header(const std::string& path, target::GfxImage* image)
		{
			assetmanager::dumper write;
			if (!write.open(path))
			{
				throw std::runtime_error(std::format("cannot write \"{}\"", path));
			}

			write.dump_single(image);
			write.dump_string(image->name);
			if (image->pixelData)
			{
				write.dump_array(image->pixelData, image->dataLen1);
			}

			write.close();
		}

		void write_streams(target::GfxImage& image, const DirectX::ScratchImage& levels)
		{
			const auto& metadata = levels.GetMetadata();
			auto size = levels.GetPixelsSize();
			image.streamed = 1;
			image.width = 1;
			image.height = 1;
			image.levelCount = 1;
			image.dataLen2 = static_cast<unsigned int>(size);
			for (auto level = 0u; level < 4; level++)
			{
				std::string pixels;
				for (auto mip = level; mip < (level == 3 ? metadata.mipLevels : level + 1); mip++)
				{
					const auto* source = levels.GetImage(mip, 0, 0);
					pixels.append(reinterpret_cast<const char*>(source->pixels), source->slicePitch);
				}

				auto& stream = image.streams[3 - level];
				stream.width = static_cast<unsigned short>(metadata.width >> level);
				stream.height = static_cast<unsigned short>(metadata.height >> level);
				stream.levelCountAndSize.pixelSize = static_cast<int>(size);
				stream.levelCountAndSize.levelCount = static_cast<int>(metadata.mipLevels - level);
				size -= levels.GetImage(level, 0, 0)->slicePitch;
				utils::io::write_file(std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), image.name, 3 - level), pixels, false);
			}

			dump_header(std::format("streamed_images\\{}.h1Image", image.name), &image);
		}

		void write(const std::string& name, const DirectX::ScratchImage& levels)
		{
			const auto& metadata = levels.GetMetadata();
			target::GfxImage image{};
			image.imageFormat = metadata.format;
			image.mapType = target::MAPTYPE_2D;
			image.semantic = target::TS_2D;
			image.category = target::IMG_CATEGORY_LOAD_FROM_FILE;
			image.flags = metadata.mipLevels == 1 ? 2 : 0; // no picmip (sub_1405DCED0)
			image.width = static_cast<unsigned short>(metadata.width);
			image.height = static_cast<unsigned short>(metadata.height);
			image.depth = 1;
			image.numElements = 1;
			image.levelCount = static_cast<unsigned char>(metadata.mipLevels);
			image.name = name.data();

			const auto has_whole_blocks = metadata.width % 32 == 0 && metadata.height % 32 == 0;
			if (std::max(metadata.width, metadata.height) >= 512 && metadata.mipLevels >= 4 && has_whole_blocks)
			{
				write_streams(image, levels);
				return;
			}

			image.dataLen1 = static_cast<unsigned int>(levels.GetPixelsSize());
			image.dataLen2 = image.dataLen1;
			image.pixelData = levels.GetPixels();
			dump_header(std::format("images\\{}.h1Image", name), &image);
		}
	}

	bool is_srgb(const GfxImage* handle)
	{
		return DirectX::IsSRGB(get_dxgi_format(find_image(handle)->format));
	}

	std::string dump(const GfxImage* handle)
	{
		const std::string source_name = handle->name;
		if (source_name == "$black" || source_name == "$white" || source_name == "$identitynormalmap")
		{
			add_csv_row("image", source_name, true);
			return source_name;
		}

		const auto* image = find_image(handle);
		const auto name = get_name(image);
		if (!mark_dumped(ASSET_TYPE_IMAGE, name))
		{
			return name;
		}

		if ((image->flags & IMG_DISK_FLAG_MAPTYPE_MASK) != IMG_DISK_FLAG_MAPTYPE_2D)
		{
			throw std::runtime_error(std::format("image \"{}\" is not a 2D image", image->name));
		}

		const auto pixels = read_levels(image);
		DirectX::ScratchImage levels;
		if (FAILED(levels.Initialize2D(get_h1_format(get_dxgi_format(image->format)), image->width, image->height, 1, image->levelCount))
			|| levels.GetPixelsSize() != pixels.size())
		{
			throw std::runtime_error(std::format("image \"{}\" ({}x{}, {} levels) has {} bytes", image->name, image->width, image->height, image->levelCount, pixels.size()));
		}

		std::memcpy(levels.GetPixels(), pixels.data(), pixels.size());
		write(name, levels);
		add_csv_row("image", name);
		return name;
	}
}
