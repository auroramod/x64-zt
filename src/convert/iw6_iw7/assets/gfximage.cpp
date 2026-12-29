#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"

#include <io/game_files.hpp>

#include <utils/compression.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::gfximage
{
	namespace
	{
		namespace target = zonetool::iw7;

		std::unordered_set<std::string> dumped_images;

		std::string clean_name(std::string name)
		{
			std::ranges::replace(name, '*', '_');
			return name;
		}

		unsigned int get_type_flags(const target::MapType type)
		{
			switch (type)
			{
			case target::MAPTYPE_1D:
				return target::IMG_DISK_FLAG_MAPTYPE_1D;
			case target::MAPTYPE_3D:
				return target::IMG_DISK_FLAG_MAPTYPE_3D;
			case target::MAPTYPE_CUBE:
				return target::IMG_DISK_FLAG_MAPTYPE_CUBE;
			case target::MAPTYPE_ARRAY:
				return target::IMG_DISK_FLAG_MAPTYPE_ARRAY;
			default:
				return 0;
			}
		}

		void dump_streams(const GfxImage* image, target::GfxImage& new_image)
		{
			for (auto i = 0u; i < std::size(image->streams); i++)
			{
				if (!image->streams[i].levelCountAndSize.levelCount)
				{
					continue;
				}

				const auto pixels = read_stream_pixels(image, i);
				if (!pixels || pixels->empty())
				{
					ZONETOOL_WARNING("Image \"%s\" has no pixels in stream %u", image->name, i);
					continue;
				}

				utils::io::write_file(std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), clean_name(image->name), i), *pixels, false);
			}

			new_image.streamed = true;
		}
	}

	target::TextureSemantic convert_semantic(const unsigned char semantic)
	{
		switch (semantic)
		{
		case TS_FUNCTION:
			return target::TS_FUNCTION;
		case TS_COLOR_MAP:
			return target::TS_COLOR_MAP;
		case TS_DETAIL_MAP:
			return target::TS_DETAIL_MAP;
		case TS_NORMAL_MAP:
			return target::TS_NORMAL_MAP;
		case TS_SPECULAR_MAP:
			return target::TS_SPECULAR_MAP;
		case TS_DISPLACEMENT_MAP:
			return target::TS_DISPLACEMENT_MAP;
		case TS_PARALLAX_MAP:
			return target::TS_PARALLAX_MAP;
		default:
			return target::TS_2D;
		}
	}

	std::optional<std::string> read_stream_pixels(const GfxImage* image, const unsigned int stream)
	{
		const auto& file = get_image_stream_files(image)[stream];
		if (!file.offset || !file.offsetEnd)
		{
			return {};
		}

		std::string data(file.offsetEnd - file.offset, '\0');
		const auto pak = file.fileIndex == 69
			? std::format("{}.pak", filesystem::get_fastfile()) : std::format("imagefile{}.pak", file.fileIndex);
		if (!game_files::read(game_files::get().path(pak), file.offset, data.size(), data.data()))
		{
			ZONETOOL_WARNING("Image \"%s\" is not in %s", image->name, pak.data());
			return {};
		}

		return utils::compression::zlib::decompress(data);
	}

	void dump(GfxImage* asset)
	{
		if (!dumped_images.insert(asset->name).second)
		{
			return;
		}

		target::GfxImage new_asset{};
		new_asset.name = asset->name;
		new_asset.imageFormat = asset->imageFormat;
		new_asset.mapType = static_cast<target::MapType>(asset->mapType);
		new_asset.flags = get_type_flags(new_asset.mapType) | (!asset->streamed && asset->levelCount <= 1 ? target::IMG_DISK_FLAG_NOMIPMAPS : 0);
		new_asset.semantic = convert_semantic(asset->semantic);
		new_asset.category = static_cast<target::GfxImageCategory>(std::min(asset->category, static_cast<unsigned char>(IMG_CATEGORY_RAW)));
		std::memcpy(&new_asset.picmip, &asset->picmip, sizeof(new_asset.picmip));
		new_asset.dataLen1 = asset->dataLen1;
		new_asset.dataLen2 = asset->dataLen2;
		new_asset.width = asset->width;
		new_asset.height = asset->height;
		new_asset.depth = asset->depth;
		new_asset.numElements = asset->numElements;
		new_asset.levelCount = asset->levelCount;
		new_asset.pixelData = asset->streamed ? nullptr : asset->pixelData;
		static_assert(sizeof(new_asset.streams) == sizeof(asset->streams));
		std::memcpy(new_asset.streams, asset->streams, sizeof(new_asset.streams));
		if (asset->streamed)
		{
			dump_streams(asset, new_asset);
		}

		assetmanager::dumper write;
		if (!write.open(std::format("{}\\{}.iw7Image", asset->streamed ? "streamed_images" : "images", clean_name(asset->name))))
		{
			return;
		}

		write.dump_single(&new_asset);
		write.dump_string(new_asset.name);
		if (new_asset.pixelData)
		{
			write.dump_array(new_asset.pixelData, new_asset.dataLen1);
		}

		write.close();
	}

	void clear()
	{
		dumped_images.clear();
	}
}
