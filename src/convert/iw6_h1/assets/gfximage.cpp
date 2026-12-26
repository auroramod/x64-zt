#include <std_include.hpp>
#include "../include.hpp"
#include "gfximage.hpp"

#include <utils/io.hpp>
#include <utils/string.hpp>
#include <formats/archives/compression.hpp>
#include <io/game_files.hpp>

#pragma warning( push )
#pragma warning( disable : 4459 )
#include <DirectXTex.h>
#pragma warning( pop )

#include <zlib.h>

namespace zonetool::iw6
{
	namespace converter::h1
	{
		namespace gfximage
		{
			namespace
			{
				std::string clean_name(const std::string& name)
				{
					auto new_name = name;

					for (auto i = 0u; i < name.size(); i++)
					{
						switch (new_name[i])
						{
						case '*':
							new_name[i] = '_';
							break;
						}
					}

					return new_name;
				}

				bool is_secondary_lightmap(const std::string_view name)
				{
					return name.starts_with("*lightmap") && name.ends_with("_secondary");
				}

				std::vector<unsigned char> rescale_falloff_row(const GfxImage* image) // h1 uses the real width (0x66A639)
				{
					std::vector<unsigned char> pixels(image->pixelData, image->pixelData + image->dataLen1);
					for (auto x = 0u; x < image->width; x++)
					{
						const auto position = std::max((x + 0.5f) * image->width / 1024.0f - 0.5f, 0.0f);
						const auto first = std::min(static_cast<unsigned int>(position), image->width - 1u);
						const auto second = std::min(first + 1, image->width - 1u);
						for (auto channel = 0u; channel < 4; channel++)
						{
							const auto value = std::lerp(static_cast<float>(image->pixelData[first * 4 + channel]),
								static_cast<float>(image->pixelData[second * 4 + channel]), position - static_cast<float>(first));
							pixels[x * 4 + channel] = static_cast<unsigned char>(std::lround(value));
						}
					}
					return pixels;
				}
			}

			void dump_streamed_image(GfxImage* image, const std::string& ext)
			{
				for (auto i = 0u; i < 4; i++)
				{
					const auto stream_file = &get_image_stream_files(image)[i];
					if (stream_file->offset == 0 || stream_file->offsetEnd == 0)
					{
						continue;
					}

					const auto imagefile_path = stream_file->fileIndex == 69
						? std::format("{}.pak", filesystem::get_fastfile())
						: std::format("imagefile{}.pak", stream_file->fileIndex);
					std::string buffer;
					const auto size = stream_file->offsetEnd - stream_file->offset;
					buffer.resize(size);
					if (!game_files::read(game_files::get().path(imagefile_path), stream_file->offset, size, buffer.data()))
					{
						continue;
					}

					try
					{
						const auto get_pixel_size_for_stream = [](GfxImage* image, int stream) -> int
						{
							if (stream > 0)
							{
								return image->streams[stream].levelCountAndSize.pixelSize - image->streams[stream - 1].levelCountAndSize.pixelSize;
							}

							return image->streams[stream].levelCountAndSize.pixelSize;
						};
						const auto pixel_size = get_pixel_size_for_stream(image, i);

						std::string pixel_data;
						pixel_data.resize(pixel_size);

						auto pixel_data_size = static_cast<uLongf>(pixel_data.size());
						if (uncompress(reinterpret_cast<Bytef*>(pixel_data.data()), &pixel_data_size, reinterpret_cast<const Bytef*>(buffer.data()),
							static_cast<uLong>(buffer.size())) != Z_OK || pixel_data_size != pixel_data.size())
						{
							ZONETOOL_ERROR("Failed to decompress stream %d of image \"%s\"", i, image->name);
							continue;
						}

						const auto name = clean_name(image->name);

						{
							std::string parent_path = filesystem::get_dump_path() + "streamed_images\\";
							std::string raw_path = utils::string::va("%s%s_stream%i.pixels", parent_path.data(), name.data(), i);
							utils::io::write_file(raw_path, pixel_data, false);
						}
					}
					catch (...)
					{
						ZONETOOL_ERROR("Failed to dump streamed image \"%s\"", image->name);
					}
				}

				{
					const auto path = "streamed_images\\"s + clean_name(image->name) + ext;
					assetmanager::dumper write;
					if (!write.open(path))
					{
						return;
					}

					write.dump_single(image);
					write.dump_string(image->name);
					write.close();
				}
			}

			void dump(GfxImage* asset, const std::string& ext)
			{
				if (asset->streamed)
				{
					dump_streamed_image(asset, ext);
					return;
				}

				auto path = "images\\"s + clean_name(asset->name) + ext;
				assetmanager::dumper write;
				if (!write.open(path))
				{
					return;
				}

				write.dump_single(asset);
				write.dump_string(asset->name);

				if (asset->pixelData && is_secondary_lightmap(asset->name) && asset->width < 1024 && asset->imageFormat == DXGI_FORMAT_R8G8B8A8_UNORM)
				{
					write.dump_array(rescale_falloff_row(asset).data(), asset->dataLen1);
				}
				else if (asset->pixelData)
				{
					write.dump_array(asset->pixelData, asset->semantic != 11 ? asset->dataLen1 : 1);
				}

				write.close();
			}

			void dump(GfxImage* asset)
			{
				dump(asset, ".h1Image");
			}
		}
	}
}