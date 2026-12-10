#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"

#include <utils/flags.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>
#include <formats/compression.hpp>
#include <formats/image_compress.hpp>

#pragma warning( push )
#pragma warning( disable : 4459 )
#include <DirectXTex.h>
#pragma warning( pop )

#include <zlib.h>

namespace zonetool::h1
{
	namespace converter::iw7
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

				void limit_streams(zonetool::iw7::GfxImage* image)
				{
					static const auto max_size = std::stoull(utils::flags::get_flag("max_image_size").value_or("0"));
					if (!max_size || !image->streamed)
					{
						return;
					}

					for (auto i = 3; i > 0; i--)
					{
						auto& stream = image->streams[i];
						if (!stream.levelCountAndSize.levelCount)
						{
							continue;
						}

						if (std::max<std::size_t>(stream.width, stream.height) <= max_size || !image->streams[i - 1].levelCountAndSize.levelCount)
						{
							break;
						}

						std::memset(&stream, 0, sizeof(stream));
						image->dataLen2 = image->streams[i - 1].levelCountAndSize.pixelSize;
						std::filesystem::remove(std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), clean_name(image->name), i));
					}
				}

				std::uint32_t fnv1a_32(const std::string_view text)
				{
					std::uint32_t hash = 2166136261u;
					for (const unsigned char ch : text)
					{
						hash ^= ch;
						hash *= 16777619u;
					}
					return hash;
				}
			}

			zonetool::iw7::TextureSemantic convert(IMG_TS ts)
			{
				switch (ts)
				{
				case TS_2D:
					return zonetool::iw7::TS_2D;
					break;
				case TS_FUNCTION:
					return zonetool::iw7::TS_FUNCTION;
					break;
				case TS_COLOR_MAP:
					return zonetool::iw7::TS_COLOR_MAP;
					break;
				case TS_DETAIL_MAP:
					return zonetool::iw7::TS_DETAIL_MAP;
					break;
				case TS_NORMAL_MAP:
					return zonetool::iw7::TS_NORMAL_MAP;
					break;
				case TS_UNUSED_2:
				case TS_UNUSED_3:
				case TS_UNUSED_4:
				case TS_UNUSED_5:
					return zonetool::iw7::TS_UNUSED_4;
					break;
				case TS_SPECULAR_MAP:
					return zonetool::iw7::TS_SPECULAR_MAP;
					break;
				case TS_OCEANFLOW_DISPLACEMENT_MAP:
					return zonetool::iw7::TS_DISPLACEMENT_MAP;
				case TS_WATER_MAP:
					return zonetool::iw7::TS_UNUSED_10;
					break;
				case TS_OCEAN_DISPLACEMENT_MAP:
					return zonetool::iw7::TS_DISPLACEMENT_MAP;
					break;
				case TS_DISPLACEMENT_MAP:
					return zonetool::iw7::TS_DISPLACEMENT_MAP;
					break;
				case TS_PARALLAX_MAP:
					return zonetool::iw7::TS_PARALLAX_MAP;
					break;
				}

				return zonetool::iw7::TS_2D;
			}

			void decode_bc5_snorm_channel(const std::uint8_t* src, float* out)
			{
				const auto e0 = static_cast<int>(static_cast<std::int8_t>(src[0]));
				const auto e1 = static_cast<int>(static_cast<std::int8_t>(src[1]));
				float palette[8]{};
				palette[0] = std::max(-1.0f, static_cast<float>(e0) / 127.0f);
				palette[1] = std::max(-1.0f, static_cast<float>(e1) / 127.0f);
				if (e0 > e1)
				{
					for (int i = 1; i <= 6; i++)
					{
						palette[1 + i] = ((7 - i) * palette[0] + i * palette[1]) / 7.0f;
					}
				}
				else
				{
					for (int i = 1; i <= 4; i++)
					{
						palette[1 + i] = ((5 - i) * palette[0] + i * palette[1]) / 5.0f;
					}
					palette[6] = -1.0f;
					palette[7] = 1.0f;
				}

				std::uint64_t bits = 0;
				for (int i = 0; i < 6; i++)
				{
					bits |= static_cast<std::uint64_t>(src[2 + i]) << (8 * i);
				}
				for (int t = 0; t < 16; t++)
				{
					out[t] = palette[(bits >> (3 * t)) & 7];
				}
			}

			void encode_bc3_alpha_u8(const std::uint8_t vals[16], std::uint8_t* dst)
			{
				std::uint8_t a0 = 0;
				std::uint8_t a1 = 255;
				for (int t = 0; t < 16; t++)
				{
					a0 = std::max(a0, vals[t]);
					a1 = std::min(a1, vals[t]);
				}
				dst[0] = a0;
				dst[1] = a1;
				if (a0 == a1)
				{
					std::memset(dst + 2, 0, 6);
					return;
				}

				int palette[8]{};
				palette[0] = a0;
				palette[1] = a1;
				for (int i = 1; i <= 6; i++)
				{
					palette[1 + i] = ((7 - i) * a0 + i * a1 + 3) / 7;
				}

				std::uint64_t bits = 0;
				for (int t = 0; t < 16; t++)
				{
					int best_idx = 0;
					int best_err = 0x7FFFFFFF;
					for (int k = 0; k < 8; k++)
					{
						const int err = std::abs(static_cast<int>(vals[t]) - palette[k]);
						if (err < best_err)
						{
							best_err = err;
							best_idx = k;
						}
					}
					bits |= static_cast<std::uint64_t>(best_idx) << (3 * t);
				}
				for (int i = 0; i < 6; i++)
				{
					dst[2 + i] = static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFF);
				}
			}

			void encode_bc3_green_u8(const std::uint8_t vals[16], std::uint8_t* dst)
			{
				std::uint8_t max_g = 0;
				std::uint8_t min_g = 255;
				for (int t = 0; t < 16; t++)
				{
					max_g = std::max(max_g, vals[t]);
					min_g = std::min(min_g, vals[t]);
				}
				const std::uint16_t g0 = max_g >> 2;
				const std::uint16_t g1 = min_g >> 2;
				const std::uint16_t c0 = static_cast<std::uint16_t>(g0 << 5);
				const std::uint16_t c1 = static_cast<std::uint16_t>(g1 << 5);
				dst[0] = static_cast<std::uint8_t>(c0 & 0xFF);
				dst[1] = static_cast<std::uint8_t>((c0 >> 8) & 0xFF);
				dst[2] = static_cast<std::uint8_t>(c1 & 0xFF);
				dst[3] = static_cast<std::uint8_t>((c1 >> 8) & 0xFF);

				if (c0 == c1)
				{
					std::memset(dst + 4, 0, 4);
					return;
				}

				const int v0 = (g0 << 2) | (g0 >> 4);
				const int v1 = (g1 << 2) | (g1 >> 4);
				const int palette[4] = { v0, v1, (2 * v0 + v1 + 1) / 3, (v0 + 2 * v1 + 1) / 3 };

				std::uint32_t idx_bits = 0;
				for (int t = 0; t < 16; t++)
				{
					int best_idx = 0;
					int best_err = 0x7FFFFFFF;
					for (int k = 0; k < 4; k++)
					{
						const int err = std::abs(static_cast<int>(vals[t]) - palette[k]);
						if (err < best_err)
						{
							best_err = err;
							best_idx = k;
						}
					}
					idx_bits |= static_cast<std::uint32_t>(best_idx) << (2 * t);
				}
				std::memcpy(dst + 4, &idx_bits, 4);
			}

			void transcode_bc5_snorm_to_iw7_bc3_normal(std::uint8_t* data, const std::size_t byte_size)
			{
				const auto blocks = byte_size / 16;
				for (std::size_t b = 0; b < blocks; b++)
				{
					auto* blk = data + b * 16;
					float xs[16]{};
					float ys[16]{};
					decode_bc5_snorm_channel(blk, xs);
					decode_bc5_snorm_channel(blk + 8, ys);

					std::uint8_t g_u8[16]{};
					std::uint8_t a_u8[16]{};
					for (int t = 0; t < 16; t++)
					{
						const float nx = xs[t];
						const float ny = ys[t];
						const float nz = std::sqrt(std::max(0.0f, 1.0f - nx * nx - ny * ny));
						const float inv_l1 = 1.0f / std::max(std::fabs(nx) + std::fabs(ny) + nz, 1e-6f);
						g_u8[t] = static_cast<std::uint8_t>(std::clamp(((nx + ny) * inv_l1 * 0.5f + 0.5f) * 255.0f + 0.5f, 0.0f, 255.0f));
						a_u8[t] = static_cast<std::uint8_t>(std::clamp(((nx - ny) * inv_l1 * 0.5f + 0.5f) * 255.0f + 0.5f, 0.0f, 255.0f));
					}

					encode_bc3_alpha_u8(a_u8, blk);
					encode_bc3_green_u8(g_u8, blk + 8);
				}
			}

			void transcode_h1_bc3_spec_to_iw7_bc3_spec(std::uint8_t* data, const std::size_t byte_size)
			{
				const auto blocks = byte_size / 16;
				for (std::size_t b = 0; b < blocks; b++)
				{
					auto* blk = data + b * 16;
					const int a0 = blk[0];
					const int a1 = blk[1];
					int palette[8]{};
					palette[0] = a0;
					palette[1] = a1;
					if (a0 > a1)
					{
						for (int k = 1; k <= 6; k++)
						{
							palette[1 + k] = ((7 - k) * a0 + k * a1) / 7;
						}
					}
					else
					{
						for (int k = 1; k <= 4; k++)
						{
							palette[1 + k] = ((5 - k) * a0 + k * a1) / 5;
						}
						palette[6] = 0;
						palette[7] = 255;
					}

					std::uint64_t bits = 0;
					for (int i = 0; i < 6; i++)
					{
						bits |= static_cast<std::uint64_t>(blk[2 + i]) << (8 * i);
					}

					std::uint8_t out_a[16]{};
					for (int t = 0; t < 16; t++)
					{
						const float g = static_cast<float>(palette[(bits >> (3 * t)) & 7]) / 255.0f;
						const float inv = 1.0f - g * 0.8f; // H1 exp(16 g), IW7 exp(20 g)
						const float a_iw7 = 1.0f - inv * inv;
						out_a[t] = static_cast<std::uint8_t>(std::clamp(a_iw7 * 255.0f + 0.5f, 0.0f, 255.0f));
					}

					encode_bc3_alpha_u8(out_a, blk);
				}
			}

			zonetool::iw7::GfxImage* convert(GfxImage* asset, utils::memory::allocator& allocator)
			{
				auto* new_asset = allocator.allocate<zonetool::iw7::GfxImage>();
				REINTERPRET_CAST_SAFE(name);

				COPY_VALUE(imageFormat);
				new_asset->flags = 0;
				COPY_VALUE_CAST(mapType); // this should be the same up till the new value
				new_asset->semantic = convert((IMG_TS)asset->semantic);
				new_asset->category = zonetool::iw7::GfxImageCategory(asset->category > 4 ? asset->category + 1 : asset->category);
				COPY_VALUE_CAST(picmip);
				COPY_VALUE_CAST(cardMemory);
				COPY_VALUE(dataLen1);
				COPY_VALUE(dataLen2);
				COPY_VALUE(width);
				COPY_VALUE(height);
				COPY_VALUE(depth);
				COPY_VALUE(numElements);
				COPY_VALUE(levelCount);
				COPY_VALUE(streamed);
				new_asset->unknown1 = 0;
				REINTERPRET_CAST_SAFE(pixelData);
				COPY_ARR(streams);

				if (!asset->streamed && asset->levelCount <= 1)
				{
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_NOMIPMAPS;
				}
				switch (new_asset->mapType)
				{
				case zonetool::iw7::MAPTYPE_1D:
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_MAPTYPE_1D;
					break;
				case zonetool::iw7::MAPTYPE_3D:
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_MAPTYPE_3D;
					break;
				case zonetool::iw7::MAPTYPE_CUBE:
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_MAPTYPE_CUBE;
					break;
				case zonetool::iw7::MAPTYPE_ARRAY:
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_MAPTYPE_ARRAY;
					break;
				case zonetool::iw7::MAPTYPE_CUBE_ARRAY:
					new_asset->flags |= zonetool::iw7::IMG_DISK_FLAG_MAPTYPE_CUBE_ARRAY;
					break;
				default:
					break;
				}

				if (asset->imageFormat == DXGI_FORMAT_BC5_SNORM && new_asset->semantic == zonetool::iw7::TS_NORMAL_MAP)
				{
					new_asset->imageFormat = DXGI_FORMAT_BC3_UNORM;
					if (!asset->streamed && asset->pixelData && asset->dataLen1 > 0)
					{
						auto* copy = allocator.allocate_array<std::uint8_t>(asset->dataLen1);
						std::memcpy(copy, asset->pixelData, asset->dataLen1);
						transcode_bc5_snorm_to_iw7_bc3_normal(copy, asset->dataLen1);
						new_asset->pixelData = copy;
					}
				}
				else if (asset->imageFormat == DXGI_FORMAT_BC3_UNORM && new_asset->semantic == zonetool::iw7::TS_SPECULAR_MAP)
				{
					if (!asset->streamed && asset->pixelData && asset->dataLen1 > 0)
					{
						auto* copy = allocator.allocate_array<std::uint8_t>(asset->dataLen1);
						std::memcpy(copy, asset->pixelData, asset->dataLen1);
						transcode_h1_bc3_spec_to_iw7_bc3_spec(copy, asset->dataLen1);
						new_asset->pixelData = copy;
					}
				}

				return new_asset;
			}

			std::optional<std::string> read_stream_pixels(const GfxImage* image, const unsigned int stream)
			{
				const auto& stream_file = get_image_stream_files(image)[stream];
				if (stream_file.offset == 0 || stream_file.offsetEnd == 0)
				{
					return {};
				}

				const auto filename = stream_file.fileIndex == XStreamFile::zone_pak_file_index
					? filesystem::get_fastfile() + ".pak"
					: std::format("imagefile{}.pak", stream_file.fileIndex);
				std::ifstream imagefile(filesystem::get_zone_path(filename) + filename, std::ios::binary);
				if (!imagefile.is_open())
				{
					return {};
				}

				std::string buffer(stream_file.offsetEnd - stream_file.offset, '\0');
				imagefile.seekg(stream_file.offset);
				imagefile.read(buffer.data(), buffer.size());
				return compression::lz4::decompress_lz4_block(buffer);
			}

			void dump_streamed_image(GfxImage* image)
			{
				const auto name = clean_name(image->name);

				try
				{
					for (auto i = 0u; i < 4; i++)
					{
						std::string parent_path = filesystem::get_dump_path() + "streamed_images\\";
						std::string raw_path = utils::string::va("%s%s_stream%i.pixels", parent_path.data(), name.data(), i);
						if (!utils::flags::has_flag("no_cache") && utils::io::file_exists(raw_path))
						{
							// already dumped this stream, skip it to speedup the process
							continue;
						}

						auto pixels = read_stream_pixels(image, i);
						if (!pixels)
						{
							continue;
						}

						auto& pixel_data = *pixels;
						const auto converted_semantic = convert((IMG_TS)image->semantic);
						if (image->imageFormat == DXGI_FORMAT_BC5_SNORM && converted_semantic == zonetool::iw7::TS_NORMAL_MAP)
						{
							transcode_bc5_snorm_to_iw7_bc3_normal(reinterpret_cast<std::uint8_t*>(pixel_data.data()), pixel_data.size());
						}
						else if (image->imageFormat == DXGI_FORMAT_BC3_UNORM && converted_semantic == zonetool::iw7::TS_SPECULAR_MAP)
						{
							transcode_h1_bc3_spec_to_iw7_bc3_spec(reinterpret_cast<std::uint8_t*>(pixel_data.data()), pixel_data.size());
						}
						utils::io::write_file(raw_path, pixel_data, false);

					}
				}
				catch (...)
				{
					ZONETOOL_ERROR("Failed to dump streamed image \"%s\"", image->name);
				}

				utils::memory::allocator allocator;
				auto* new_asset = convert(image, allocator);
				limit_streams(new_asset);

				const auto path = "streamed_images\\"s + name + ".iw7Image"s;
				assetmanager::dumper write;
				if (!write.open(path))
				{
					return;
				}

				write.dump_single(new_asset);
				write.dump_string(new_asset->name);
				write.close();
			}

			void dump(GfxImage* asset)
			{
				if (asset->streamed)
				{
					dump_streamed_image(asset);
					return;
				}

				utils::memory::allocator allocator;
				auto* new_asset = convert(asset, allocator);

				auto path = "images\\"s + clean_name(new_asset->name) + ".iw7Image"s;
				assetmanager::dumper write;
				if (!write.open(path))
				{
					return;
				}

				write.dump_single(new_asset);
				write.dump_string(new_asset->name);

				if (new_asset->pixelData)
				{
					write.dump_array(new_asset->pixelData, new_asset->dataLen1);
				}

				write.close();
			}

			namespace
			{
				float srgb_to_linear(const float value)
				{
					return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
				}

				float linear_to_srgb(const float value)
				{
					return value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
				}

				std::array<std::uint8_t, 256> get_reveal_table(const float sharpness, const bool srgb)
				{
					std::array<std::uint8_t, 256> table{};
					for (auto i = 0u; i < table.size(); i++)
					{
						const auto value = srgb ? srgb_to_linear(i / 255.0f) : i / 255.0f;
						const auto height = std::clamp(1.0f - std::sqrt((value + 0.5f / sharpness) * 0.5f), 0.0f, 1.0f);
						table[i] = static_cast<std::uint8_t>(std::lround((srgb ? linear_to_srgb(height) : height) * 255.0f));
					}

					return table;
				}

				std::size_t get_level_count(const DXGI_FORMAT format, const std::size_t width, const std::size_t height, const std::size_t size)
				{
					std::size_t total = 0;
					for (auto level = 0u; (width >> level) || (height >> level); level++)
					{
						std::size_t row_pitch{};
						std::size_t slice_pitch{};
						if (FAILED(DirectX::ComputePitch(format, std::max<std::size_t>(width >> level, 1), std::max<std::size_t>(height >> level, 1), row_pitch, slice_pitch)))
						{
							return 0;
						}

						total += slice_pitch;
						if (total >= size)
						{
							return total == size ? level + 1 : 0;
						}
					}

					return 0;
				}

				std::optional<std::string> remap_rgba(const DXGI_FORMAT format, const std::size_t width, const std::size_t height,
					const std::string_view pixels, const std::array<std::uint8_t, 256>& rgb_table,
					const std::array<std::uint8_t, 256>& alpha_table)
				{
					const auto linear_format = DirectX::MakeLinear(format);
					const auto level_count = get_level_count(linear_format, width, height, pixels.size());
					DirectX::ScratchImage source;
					if (FAILED(source.Initialize2D(linear_format, width, height, 1, level_count)) || source.GetPixelsSize() != pixels.size())
					{
						return {};
					}

					std::memcpy(source.GetPixels(), pixels.data(), pixels.size());

					DirectX::ScratchImage decoded;
					const auto decode_result = DirectX::IsCompressed(linear_format)
						? DirectX::Decompress(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R8G8B8A8_UNORM, decoded)
						: DirectX::Convert(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R8G8B8A8_UNORM,
							DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
					if (FAILED(decode_result))
					{
						return {};
					}

					for (auto i = 0u; i < decoded.GetImageCount(); i++)
					{
						const auto& image = decoded.GetImages()[i];
						for (auto row = 0u; row < image.height; row++)
						{
							auto* texel = image.pixels + row * image.rowPitch;
							for (auto column = 0u; column < image.width; column++, texel += 4)
							{
								texel[0] = rgb_table[texel[0]];
								texel[1] = rgb_table[texel[1]];
								texel[2] = rgb_table[texel[2]];
								texel[3] = alpha_table[texel[3]];
							}
						}
					}

					DirectX::ScratchImage encoded;
					if (DirectX::IsCompressed(linear_format))
					{
						auto compressed = image_compress::compress(decoded, linear_format, DirectX::TEX_COMPRESS_DEFAULT);
						if (!compressed)
						{
							return {};
						}

						encoded = std::move(*compressed);
					}
					else if (FAILED(DirectX::Convert(decoded.GetImages(), decoded.GetImageCount(), decoded.GetMetadata(), linear_format,
						DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, encoded)))
					{
						return {};
					}

					if (encoded.GetPixelsSize() != pixels.size())
					{
						return {};
					}

					return std::string(reinterpret_cast<const char*>(encoded.GetPixels()), encoded.GetPixelsSize());
				}

				std::optional<std::string> remap_red(const DXGI_FORMAT format, const std::size_t width, const std::size_t height,
					const std::string_view pixels, const std::array<std::uint8_t, 256>& table)
				{
					const auto linear_format = DirectX::MakeLinear(format);
					const auto level_count = get_level_count(linear_format, width, height, pixels.size());
					DirectX::ScratchImage source;
					if (FAILED(source.Initialize2D(linear_format, width, height, 1, level_count)) || source.GetPixelsSize() != pixels.size())
					{
						return {};
					}

					std::memcpy(source.GetPixels(), pixels.data(), pixels.size());

					DirectX::ScratchImage decoded;
					const auto decode_result = DirectX::IsCompressed(linear_format)
						? DirectX::Decompress(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R8G8B8A8_UNORM, decoded)
						: DirectX::Convert(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R8G8B8A8_UNORM,
							DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
					if (FAILED(decode_result))
					{
						return {};
					}

					for (auto i = 0u; i < decoded.GetImageCount(); i++)
					{
						const auto& image = decoded.GetImages()[i];
						for (auto row = 0u; row < image.height; row++)
						{
							auto* texel = image.pixels + row * image.rowPitch;
							for (auto column = 0u; column < image.width; column++, texel += 4)
							{
								texel[0] = table[texel[0]];
							}
						}
					}

					DirectX::ScratchImage encoded;
					if (DirectX::IsCompressed(linear_format))
					{
						auto compressed = image_compress::compress(decoded, linear_format, DirectX::TEX_COMPRESS_DEFAULT);
						if (!compressed)
						{
							return {};
						}

						encoded = std::move(*compressed);
					}
					else if (FAILED(DirectX::Convert(decoded.GetImages(), decoded.GetImageCount(), decoded.GetMetadata(), linear_format,
						DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, encoded)))
					{
						return {};
					}

					if (encoded.GetPixelsSize() != pixels.size())
					{
						return {};
					}

					return std::string(reinterpret_cast<const char*>(encoded.GetPixels()), encoded.GetPixelsSize());
				}

				GfxImage* find_loaded_image(GfxImage* image)
				{
					if (!image)
					{
						return nullptr;
					}

					if (auto* loaded = db_find_x_asset_header_safe(ASSET_TYPE_IMAGE, image->name).image)
					{
						return loaded;
					}

					return image;
				}

				std::optional<DirectX::ScratchImage> decode_top_level(GfxImage* image)
				{
					const auto format = DirectX::MakeLinear(static_cast<DXGI_FORMAT>(image->imageFormat));
					std::optional<std::string> pixels;
					std::size_t width = image->width;
					std::size_t height = image->height;
					if (image->streamed)
					{
						for (auto i = 4u; i-- > 0;)
						{
							if (image->streams[i].levelCountAndSize.levelCount)
							{
								pixels = read_stream_pixels(image, i);
								width = image->streams[i].width;
								height = image->streams[i].height;
								break;
							}
						}
					}
					else if (image->pixelData)
					{
						pixels = std::string(reinterpret_cast<const char*>(image->pixelData), image->dataLen1);
					}

					if (!pixels)
					{
						return {};
					}

					const auto level_count = get_level_count(format, width, height, pixels->size());
					DirectX::ScratchImage source;
					if (!level_count || FAILED(source.Initialize2D(format, width, height, 1, level_count)))
					{
						return {};
					}

					std::memcpy(source.GetPixels(), pixels->data(), pixels->size());

					DirectX::ScratchImage decoded;
					const auto& top = *source.GetImage(0, 0, 0);
					const auto result = DirectX::IsCompressed(format)
						? DirectX::Decompress(top, DXGI_FORMAT_R32G32B32A32_FLOAT, decoded)
						: DirectX::Convert(top, DXGI_FORMAT_R32G32B32A32_FLOAT, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, decoded);
					if (FAILED(result))
					{
						return {};
					}

					return decoded;
				}

				const float* sample_nearest(const DirectX::Image& image, const std::size_t x, const std::size_t y, const std::size_t width, const std::size_t height)
				{
					const auto source_x = std::min(x * image.width / width, image.width - 1);
					const auto source_y = std::min(y * image.height / height, image.height - 1);
					return reinterpret_cast<const float*>(image.pixels + source_y * image.rowPitch) + source_x * 4;
				}

				std::uint8_t to_unorm8(const float value)
				{
					return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
				}

				template <typename T>
				DirectX::ScratchImage build_rgba(const std::size_t width, const std::size_t height, const T& fill)
				{
					DirectX::ScratchImage result;
					result.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1);
					const auto& image = *result.GetImage(0, 0, 0);
					for (auto y = 0u; y < height; y++)
					{
						auto* texel = image.pixels + y * image.rowPitch;
						for (auto x = 0u; x < width; x++, texel += 4)
						{
							fill(x, y, texel);
						}
					}

					return result;
				}

				bool write_packed_image(GfxImage* source, const std::string& name, const DirectX::ScratchImage& rgba, const DXGI_FORMAT format,
					const zonetool::iw7::TextureSemantic semantic, const unsigned int flags, const DirectX::TEX_FILTER_FLAGS mip_filter)
				{
					const auto cleaned = clean_name(name);
					const auto& meta = rgba.GetMetadata();
					const bool make_streamed = std::max(meta.width, meta.height) >= 256;
					const auto header_path = (make_streamed ? "streamed_images\\"s : "images\\"s) + cleaned + ".iw7Image";
					if (!utils::flags::has_flag("no_cache") && utils::io::file_exists(filesystem::get_dump_path() + header_path))
					{
						return true;
					}

					DirectX::ScratchImage mips;
					if (FAILED(DirectX::GenerateMipMaps(*rgba.GetImage(0, 0, 0), mip_filter | DirectX::TEX_FILTER_FORCE_NON_WIC, 0, mips)))
					{
						ZONETOOL_WARNING("Cannot generate mips of packed image \"%s\" (%zux%zu)", name.data(), meta.width, meta.height);
						return false;
					}

					auto compressed = image_compress::compress(mips, format, DirectX::TEX_COMPRESS_DEFAULT);
					if (!compressed)
					{
						ZONETOOL_WARNING("Cannot compress packed image \"%s\" (%zux%zu)", name.data(), meta.width, meta.height);
						return false;
					}

					utils::memory::allocator allocator;
					auto* image = convert(source, allocator);
					image->name = name.data();
					image->imageFormat = format;
					image->mapType = zonetool::iw7::MAPTYPE_2D;
					image->semantic = semantic;
					std::memset(image->streams, 0, sizeof(image->streams));

					const auto mip_levels = compressed->GetMetadata().mipLevels;
					if (make_streamed && mip_levels >= 2)
					{
						const auto max_dim = std::max(compressed->GetMetadata().width, compressed->GetMetadata().height);
						std::size_t stream0_mip = 0;
						while ((max_dim >> stream0_mip) > 128 && stream0_mip < 3 && stream0_mip + 1 < mip_levels)
						{
							stream0_mip++;
						}
						const auto num_streams = stream0_mip + 1;

						image->flags = flags | zonetool::iw7::IMG_DISK_FLAG_STREAMED;
						image->category = zonetool::iw7::IMG_CATEGORY_LOAD_FROM_FILE;
						std::memset(&image->picmip, 0, sizeof(image->picmip));
						std::memset(&image->cardMemory, 0, sizeof(image->cardMemory));
						image->width = 1;
						image->height = 1;
						image->depth = 1;
						image->numElements = 1;
						image->levelCount = 1;
						image->streamed = 1;
						image->unknown1 = 0;
						image->pixelData = nullptr;

						unsigned int cumulative_bytes = 0;
						for (std::size_t s = 0; s < num_streams; s++)
						{
							const auto first_mip = (num_streams - 1) - s;
							const auto end_mip = s == 0 ? mip_levels : first_mip + 1;
							std::string stream_bytes;
							for (std::size_t m = first_mip; m < end_mip; m++)
							{
								const auto* mip = compressed->GetImage(m, 0, 0);
								stream_bytes.append(reinterpret_cast<const char*>(mip->pixels), mip->slicePitch);
							}

							const auto stream_path = std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), cleaned, s);
							if (!utils::io::write_file(stream_path, stream_bytes, false))
							{
								ZONETOOL_WARNING("Cannot write stream %zu of packed image \"%s\"", s, name.data());
								return false;
							}

							cumulative_bytes += static_cast<unsigned int>(stream_bytes.size());
							const auto* top_mip = compressed->GetImage(first_mip, 0, 0);
							image->streams[s].width = static_cast<unsigned short>(top_mip->width);
							image->streams[s].height = static_cast<unsigned short>(top_mip->height);
							image->streams[s].levelCountAndSize.levelCount = static_cast<unsigned int>(mip_levels - first_mip);
							image->streams[s].levelCountAndSize.pixelSize = cumulative_bytes;
						}

						image->dataLen1 = 0;
						image->dataLen2 = cumulative_bytes;
						limit_streams(image);

						assetmanager::dumper write;
						if (!write.open(header_path))
						{
							ZONETOOL_WARNING("Cannot open \"%s\"", header_path.data());
							return false;
						}

						write.dump_single(image);
						write.dump_string(image->name);
						write.close();
						return true;
					}

					image->flags = flags;
					image->width = static_cast<unsigned short>(compressed->GetMetadata().width);
					image->height = static_cast<unsigned short>(compressed->GetMetadata().height);
					image->depth = 1;
					image->numElements = 1;
					image->levelCount = static_cast<unsigned char>(mip_levels);
					image->dataLen1 = static_cast<unsigned int>(compressed->GetPixelsSize());
					image->dataLen2 = image->dataLen1;
					image->streamed = false;
					image->pixelData = compressed->GetPixels();

					assetmanager::dumper write;
					if (!write.open("images\\"s + cleaned + ".iw7Image"))
					{
						ZONETOOL_WARNING("Cannot open \"%s\"", ("images\\"s + cleaned + ".iw7Image").data());
						return false;
					}

					write.dump_single(image);
					write.dump_string(image->name);
					write.dump_array(image->pixelData, image->dataLen1);
					write.close();
					return true;
				}
			}

			std::optional<packed_images> dump_packed(GfxImage* color, GfxImage* normal, GfxImage* specular, GfxImage* occlusion)
			{
				color = find_loaded_image(color);
				normal = normal && normal->name[0] != '$' ? find_loaded_image(normal) : nullptr;
				specular = find_loaded_image(specular);
				occlusion = occlusion && occlusion->name[0] != '$' ? find_loaded_image(occlusion) : nullptr;
				if (!color)
				{
					return {};
				}

				try
				{
					const auto color_pixels = decode_top_level(color);
					const auto normal_pixels = normal ? decode_top_level(normal) : std::nullopt;
					const auto specular_pixels = specular ? decode_top_level(specular) : std::nullopt;
					const auto occlusion_pixels = occlusion ? decode_top_level(occlusion) : std::nullopt;
					if (!color_pixels || (normal && !normal_pixels) || (specular && !specular_pixels) || (occlusion && !occlusion_pixels))
					{
						return {};
					}

					const auto& color_image = *color_pixels->GetImage(0, 0, 0);
					const auto width = color_image.width;
					const auto height = color_image.height;
					const auto signed_normal = normal && DirectX::FormatDataType(static_cast<DXGI_FORMAT>(normal->imageFormat)) == DirectX::FORMAT_TYPE_SNORM;

					const auto color_specular = build_rgba(width, height, [&](const std::size_t x, const std::size_t y, std::uint8_t* out)
					{
						const auto* source = sample_nearest(color_image, x, y, width, height);
						out[0] = to_unorm8(source[0]);
						out[1] = to_unorm8(source[1]);
						out[2] = to_unorm8(source[2]);
						if (specular_pixels)
						{
							const auto* spec_src = sample_nearest(*specular_pixels->GetImage(0, 0, 0), x, y, width, height);
							const float spec_lum = srgb_to_linear(spec_src[0]) * 0.2126f
								+ srgb_to_linear(spec_src[1]) * 0.7152f
								+ srgb_to_linear(spec_src[2]) * 0.0722f;
							const float f0 = spec_lum <= 0.20f
								? std::clamp(spec_lum, 0.01f, 0.095f)
								: std::clamp(0.10f + (spec_lum - 0.20f) / 0.80f * 0.90f, 0.10f, 1.0f);
							out[3] = to_unorm8(f0);
						}
						else
						{
							out[3] = 10;
						}
					});

					const auto alpha = build_rgba(width, height, [&](const std::size_t x, const std::size_t y, std::uint8_t* out)
					{
						out[0] = to_unorm8(sample_nearest(color_image, x, y, width, height)[3]);
						out[1] = out[0];
						out[2] = out[0];
						out[3] = 255;
					});

					const auto normal_width = normal_pixels ? normal_pixels->GetImage(0, 0, 0)->width : width;
					const auto normal_height = normal_pixels ? normal_pixels->GetImage(0, 0, 0)->height : height;
					const auto normal_gloss = build_rgba(normal_width, normal_height, [&](const std::size_t x, const std::size_t y, std::uint8_t* out)
					{
						auto normal_x = 0.0f;
						auto normal_y = 0.0f;
						if (normal_pixels)
						{
							const auto* source = sample_nearest(*normal_pixels->GetImage(0, 0, 0), x, y, normal_width, normal_height);
							normal_x = signed_normal ? source[0] : source[0] * 2.0f - 1.0f;
							normal_y = signed_normal ? source[1] : source[1] * 2.0f - 1.0f;
						}

						const auto normal_z = std::sqrt(std::max(0.0f, 1.0f - normal_x * normal_x - normal_y * normal_y));
						const auto inverse_length = 1.0f / std::max(std::fabs(normal_x) + std::fabs(normal_y) + normal_z, 1e-6f);

						auto gloss = 64.0f / 255.0f;
						if (specular_pixels)
						{
							const auto inverse = 1.0f - sample_nearest(*specular_pixels->GetImage(0, 0, 0), x, y, normal_width, normal_height)[3] * 0.8f; // H1 exp(16 g), IW7 exp(20 g)
							gloss = 1.0f - inverse * inverse;
						}

						out[0] = to_unorm8(gloss);
						out[1] = to_unorm8((normal_x + normal_y) * inverse_length * 0.5f + 0.5f);
						out[2] = occlusion_pixels ? to_unorm8(sample_nearest(*occlusion_pixels->GetImage(0, 0, 0), x, y, normal_width, normal_height)[0]) : 255;
						out[3] = to_unorm8((normal_x - normal_y) * inverse_length * 0.5f + 0.5f);
					});

					packed_images result;
					result.color_specular = std::format("{}_packed_cs", color->name);
					result.normal_gloss = occlusion_pixels
						? std::format("{}_{}_packed_nog_{:08x}", normal ? normal->name : "$identitynormalmap",
							specular ? specular->name : "00000000", fnv1a_32(occlusion->name))
						: std::format("{}_{}_packed_ng", normal ? normal->name : "$identitynormalmap",
							specular ? specular->name : "00000000");
					result.alpha = std::format("{}_packed_a", color->name);

					const auto written =
						write_packed_image(color, result.color_specular, color_specular, DXGI_FORMAT_BC7_UNORM, zonetool::iw7::TS_COLOR_SPECULAR_MAP,
							zonetool::iw7::IMG_DISK_FLAG_GAMMA_SRGB | zonetool::iw7::IMG_DISK_FLAG_PACKED_ATLAS | zonetool::iw7::IMG_DISK_FLAG_AUTOMETALNESS,
							DirectX::TEX_FILTER_DEFAULT | DirectX::TEX_FILTER_SRGB)
						&& write_packed_image(color, result.normal_gloss, normal_gloss, DXGI_FORMAT_BC7_UNORM, zonetool::iw7::TS_NORMAL_OCCLUSSION_GLOSS_MAP,
							zonetool::iw7::IMG_DISK_FLAG_NORMAL_OCCLUSON_GLOSS | zonetool::iw7::IMG_DISK_FLAG_GAMMA_SRGB | zonetool::iw7::IMG_DISK_FLAG_PACKED_ATLAS,
							DirectX::TEX_FILTER_DEFAULT)
						&& write_packed_image(color, result.alpha, alpha, DXGI_FORMAT_BC4_UNORM, zonetool::iw7::TS_ALPHA_REVEAL_THICKNESS_MAP,
							zonetool::iw7::IMG_DISK_FLAG_GAMMA_SRGB | zonetool::iw7::IMG_DISK_FLAG_PACKED_ATLAS,
							DirectX::TEX_FILTER_DEFAULT);
					if (!written)
					{
						ZONETOOL_WARNING("Cannot pack images of \"%s\"", color->name);
						return {};
					}

					return result;
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("Cannot pack images of \"%s\": %s", color->name, e.what());
					return {};
				}
			}

			std::string dump_reveal(GfxImage* asset, const float sharpness)
			{
				if (auto* loaded = db_find_x_asset_header_safe(ASSET_TYPE_IMAGE, asset->name).image)
				{
					asset = loaded;
				}

				const auto name = std::format("{}~rv{}", asset->name, std::lround(sharpness * 10.0f));
				const auto format = static_cast<DXGI_FORMAT>(asset->imageFormat);
				const auto table = get_reveal_table(sharpness, DirectX::IsSRGB(format));
				const auto folder = asset->streamed ? "streamed_images\\"s : "images\\"s;
				const auto header_path = folder + clean_name(name) + ".iw7Image";
				if (utils::io::file_exists(filesystem::get_dump_path() + header_path))
				{
					return name;
				}

				utils::memory::allocator allocator;
				auto* new_asset = convert(asset, allocator);
				new_asset->name = name.data();

				std::optional<std::string> resident;
				for (auto i = 0u; asset->streamed && i < 4; i++)
				{
					if (!asset->streams[i].levelCountAndSize.levelCount)
					{
						continue;
					}

					std::optional<std::string> remapped;
					try
					{
						const auto pixels = read_stream_pixels(asset, i);
						remapped = pixels ? remap_red(format, asset->streams[i].width, asset->streams[i].height, *pixels, table) : std::nullopt;
					}
					catch (const std::exception&)
					{
					}

					if (!remapped)
					{
						ZONETOOL_WARNING("Cannot remap reveal image \"%s\" stream %u", asset->name, i);
						return asset->name;
					}

					utils::io::write_file(std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), clean_name(name), i), *remapped, false);
				}

				if (!asset->streamed)
				{
					resident = asset->pixelData ? remap_red(format, asset->width, asset->height,
						{reinterpret_cast<const char*>(asset->pixelData), asset->dataLen1}, table) : std::nullopt;
					if (!resident)
					{
						ZONETOOL_WARNING("Cannot remap reveal image \"%s\"", asset->name);
						return asset->name;
					}

					new_asset->pixelData = reinterpret_cast<unsigned char*>(resident->data());
				}

				limit_streams(new_asset);
				assetmanager::dumper write;
				if (!write.open(header_path))
				{
					return asset->name;
				}

				write.dump_single(new_asset);
				write.dump_string(new_asset->name);
				if (resident)
				{
					write.dump_array(new_asset->pixelData, new_asset->dataLen1);
				}

				write.close();
				return name;
			}

			std::string dump_legacy_specular(GfxImage* asset, const float env_map_min)
			{
				if (!asset || !asset->name || !*asset->name || asset->name == "$black"sv || asset->name == "$zero"sv)
				{
					return asset && asset->name ? asset->name : "$zero";
				}

				if (auto* loaded = db_find_x_asset_header_safe(ASSET_TYPE_IMAGE, asset->name).image)
				{
					asset = loaded;
				}

				const auto clamped_min = std::clamp(env_map_min, 0.0f, 1.0f);
				const auto rgb_scale = std::sqrt(clamped_min);
				std::array<std::uint8_t, 256> rgb_table{};
				std::array<std::uint8_t, 256> alpha_table{};
				for (auto i = 0; i < 256; i++)
				{
					rgb_table[i] = static_cast<std::uint8_t>(std::clamp(std::lround(i * rgb_scale), 0l, 255l));
					const auto gloss = std::log2(std::exp2(9.377518 * (i / 255.0)) + 5.0) / 16.0;
					alpha_table[i] = static_cast<std::uint8_t>(std::clamp(std::lround(255.0 * gloss), 0l, 255l));
				}

				const auto base_name = asset->name[0] == '$' ? ("h1_"s + (asset->name + 1)) : std::string(asset->name);
				const auto name = std::format("{}~ls{}", base_name, std::lround(clamped_min * 100.0f));
				const auto folder = asset->streamed ? "streamed_images\\"s : "images\\"s;
				const auto header_path = folder + clean_name(name) + ".iw7Image";
				if (!utils::flags::has_flag("no_cache") && utils::io::file_exists(filesystem::get_dump_path() + header_path))
				{
					return name;
				}

				utils::memory::allocator allocator;
				auto* new_asset = convert(asset, allocator);
				new_asset->name = name.data();

				if (!asset->streamed && !asset->pixelData)
				{
					const auto solid = asset->name == "$gray"sv ? 128 : 255;
					std::array<unsigned char, 4 * 4 * 4> pixels{};
					for (auto i = 0u; i < pixels.size(); i += 4)
					{
						pixels[i + 0] = rgb_table[solid];
						pixels[i + 1] = rgb_table[solid];
						pixels[i + 2] = rgb_table[solid];
						pixels[i + 3] = alpha_table[solid];
					}

					new_asset->imageFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
					new_asset->width = 4;
					new_asset->height = 4;
					new_asset->depth = 1;
					new_asset->numElements = 1;
					new_asset->levelCount = 1;
					new_asset->streamed = false;
					new_asset->dataLen1 = static_cast<int>(pixels.size());
					new_asset->dataLen2 = new_asset->dataLen1;
					new_asset->pixelData = pixels.data();

					assetmanager::dumper write;
					if (!write.open("images\\"s + clean_name(name) + ".iw7Image"))
					{
						return asset->name;
					}

					write.dump_single(new_asset);
					write.dump_string(new_asset->name);
					write.dump_array(new_asset->pixelData, new_asset->dataLen1);
					write.close();
					return name;
				}

				const auto format = static_cast<DXGI_FORMAT>(asset->imageFormat);
				std::optional<std::string> resident;
				for (auto i = 0u; asset->streamed && i < 4; i++)
				{
					if (!asset->streams[i].levelCountAndSize.levelCount)
					{
						continue;
					}

					std::optional<std::string> remapped;
					try
					{
						const auto pixels = read_stream_pixels(asset, i);
						remapped = pixels ? remap_rgba(format, asset->streams[i].width, asset->streams[i].height, *pixels, rgb_table, alpha_table) : std::nullopt;
					}
					catch (const std::exception&)
					{
					}

					if (!remapped)
					{
						ZONETOOL_WARNING("Cannot remap legacy specular image \"%s\" stream %u", asset->name, i);
						return asset->name;
					}

					utils::io::write_file(std::format("{}streamed_images\\{}_stream{}.pixels", filesystem::get_dump_path(), clean_name(name), i), *remapped, false);
				}

				if (!asset->streamed)
				{
					resident = asset->pixelData ? remap_rgba(format, asset->width, asset->height,
						{reinterpret_cast<const char*>(asset->pixelData), asset->dataLen1}, rgb_table, alpha_table) : std::nullopt;
					if (!resident)
					{
						ZONETOOL_WARNING("Cannot remap legacy specular image \"%s\"", asset->name);
						return asset->name;
					}

					new_asset->pixelData = reinterpret_cast<unsigned char*>(resident->data());
				}

				limit_streams(new_asset);
				assetmanager::dumper write;
				if (!write.open(header_path))
				{
					return asset->name;
				}

				write.dump_single(new_asset);
				write.dump_string(new_asset->name);
				if (resident)
				{
					write.dump_array(new_asset->pixelData, new_asset->dataLen1);
				}

				write.close();
				return name;
			}

			std::string dump_packed_reveal(GfxImage* color, GfxImage* reveal, const float sharpness)
			{
				color = color && color->name[0] != '$' ? find_loaded_image(color) : nullptr;
				reveal = find_loaded_image(reveal);
				if (!reveal)
				{
					return "$white";
				}

				const auto name = color
					? std::format("{}_{}~pr{}", color->name, reveal->name, std::lround(sharpness * 10.0f))
					: std::format("{}~pr{}", reveal->name, std::lround(sharpness * 10.0f));
				const auto cleaned = clean_name(name);
				if (utils::io::file_exists(filesystem::get_dump_path() + "images\\"s + cleaned + ".iw7Image")
					|| utils::io::file_exists(filesystem::get_dump_path() + "streamed_images\\"s + cleaned + ".iw7Image"))
				{
					return name;
				}

				try
				{
					const auto rev_pixels = decode_top_level(reveal);
					if (!rev_pixels)
					{
						return "$white";
					}
					const auto col_pixels = color ? decode_top_level(color) : std::nullopt;
					const auto& rev_img = *rev_pixels->GetImage(0, 0, 0);
					const auto* col_img = col_pixels ? col_pixels->GetImage(0, 0, 0) : nullptr;
					const auto width = std::max(rev_img.width, col_img ? col_img->width : std::size_t{0});
					const auto height = std::max(rev_img.height, col_img ? col_img->height : std::size_t{0});

					const auto table = get_reveal_table(sharpness, false);
					const auto rgba = build_rgba(width, height, [&](const std::size_t x, const std::size_t y, std::uint8_t* out)
					{
						const auto* src = sample_nearest(rev_img, x, y, width, height);
						out[0] = col_img ? to_unorm8(sample_nearest(*col_img, x, y, width, height)[3]) : 255;
						out[1] = table[to_unorm8(src[0])];
						out[2] = 255;
						out[3] = 255;
					});

					if (!write_packed_image(reveal, name, rgba, DXGI_FORMAT_BC7_UNORM, zonetool::iw7::TS_ALPHA_REVEAL_THICKNESS_MAP,
						zonetool::iw7::IMG_DISK_FLAG_PACKED_ATLAS, DirectX::TEX_FILTER_DEFAULT))
					{
						return "$white";
					}

					return name;
				}
				catch (const std::exception&)
				{
					return "$white";
				}
			}

			std::string dump_detail_color(GfxImage* color, GfxImage* detail, const bool mask_alpha)
			{
				color = find_loaded_image(color);
				detail = find_loaded_image(detail);
				if (!color || !detail)
				{
					return {};
				}

				const auto name = std::format("{}_{}", color->name, detail->name);
				const auto cleaned = clean_name(name);
				if (!utils::flags::has_flag("no_cache") && (utils::io::file_exists(filesystem::get_dump_path() + "images\\"s + cleaned + ".iw7Image")
					|| utils::io::file_exists(filesystem::get_dump_path() + "streamed_images\\"s + cleaned + ".iw7Image")))
				{
					return name;
				}

				try
				{
					const auto color_pixels = decode_top_level(color);
					const auto detail_pixels = decode_top_level(detail);
					if (!color_pixels || !detail_pixels)
					{
						return {};
					}

					const auto& color_image = *color_pixels->GetImage(0, 0, 0);
					const auto& detail_image = *detail_pixels->GetImage(0, 0, 0);
					const auto texel_count = static_cast<float>(detail_image.width * detail_image.height);
					std::array<float, 3> offset{-0.5f, -0.5f, -0.5f};
					for (auto y = 0u; y < detail_image.height; y++)
					{
						for (auto x = 0u; x < detail_image.width; x++)
						{
							const auto* texel = sample_nearest(detail_image, x, y, detail_image.width, detail_image.height);
							for (auto channel = 0u; channel < offset.size(); channel++)
							{
								offset[channel] += texel[channel] / texel_count;
							}
						}
					}

					const auto rgba = build_rgba(color_image.width, color_image.height, [&](const std::size_t x, const std::size_t y, std::uint8_t* out)
					{
						const auto* source = sample_nearest(color_image, x, y, color_image.width, color_image.height);
						const auto mask = mask_alpha ? source[3] : 1.0f;
						for (auto channel = 0u; channel < offset.size(); channel++)
						{
							out[channel] = to_unorm8(source[channel] + offset[channel] * mask);
						}
						out[3] = to_unorm8(source[3]);
					});

					if (!write_packed_image(color, name, rgba, static_cast<DXGI_FORMAT>(color->imageFormat), zonetool::iw7::TS_COLOR_MAP, 0,
						DirectX::TEX_FILTER_DEFAULT))
					{
						return {};
					}

					return name;
				}
				catch (const std::exception&)
				{
					return {};
				}
			}

			void dump_scaled_bc6h_cube(GfxImage* asset, const float scale)
			{
				if (!asset || !asset->name)
				{
					return;
				}
				if (!asset->pixelData)
				{
					if (auto* loaded = db_find_x_asset_header_safe(ASSET_TYPE_IMAGE, asset->name).image)
					{
						asset = loaded;
					}
				}
				if (!asset || asset->streamed || !asset->pixelData || asset->imageFormat != DXGI_FORMAT_BC6H_UF16
					|| asset->mapType != MAPTYPE_CUBE || !asset->width || !asset->height || !asset->levelCount)
				{
					return;
				}

				DirectX::ScratchImage src_img;
				if (FAILED(src_img.InitializeCube(DXGI_FORMAT_BC6H_UF16, asset->width, asset->height, 1, asset->levelCount))
					|| src_img.GetPixelsSize() != asset->dataLen1)
				{
					ZONETOOL_WARNING("Cannot initialize sky cubemap \"%s\" (%ux%u, mips=%u, size=%zu/%u)",
						asset->name, asset->width, asset->height, asset->levelCount, src_img.GetPixelsSize(), asset->dataLen1);
					return;
				}
				std::memcpy(src_img.GetPixels(), asset->pixelData, asset->dataLen1);

				DirectX::ScratchImage decoded;
				if (FAILED(DirectX::Decompress(src_img.GetImages(), src_img.GetImageCount(), src_img.GetMetadata(),
					DXGI_FORMAT_R32G32B32A32_FLOAT, decoded)))
				{
					ZONETOOL_WARNING("Failed to decompress sky cubemap \"%s\"", asset->name);
					return;
				}

				auto* px = reinterpret_cast<float*>(decoded.GetPixels());
				const std::size_t count = decoded.GetPixelsSize() / sizeof(float);
				for (std::size_t i = 0; i + 3 < count; i += 4)
				{
					px[i + 0] = std::clamp(px[i + 0] * scale, 0.0f, 65504.0f);
					px[i + 1] = std::clamp(px[i + 1] * scale, 0.0f, 65504.0f);
					px[i + 2] = std::clamp(px[i + 2] * scale, 0.0f, 65504.0f);
				}

				auto compressed = image_compress::compress(decoded, DXGI_FORMAT_BC6H_UF16, DirectX::TEX_COMPRESS_PARALLEL);
				if (!compressed || compressed->GetPixelsSize() != asset->dataLen1)
				{
					ZONETOOL_WARNING("Failed to recompress sky cubemap \"%s\"", asset->name);
					return;
				}

				utils::memory::allocator allocator;
				auto* new_asset = convert(asset, allocator);
				new_asset->pixelData = compressed->GetPixels();

				const auto header_path = "images\\"s + clean_name(asset->name) + ".iw7Image";
				assetmanager::dumper write;
				if (!write.open(header_path))
				{
					return;
				}
				write.dump_single(new_asset);
				write.dump_string(new_asset->name);
				write.dump_array(new_asset->pixelData, new_asset->dataLen1);
				write.close();

				ZONETOOL_INFO("Scaled sky cubemap \"%s\" by %g", asset->name, scale);
			}
		}
	}
}
