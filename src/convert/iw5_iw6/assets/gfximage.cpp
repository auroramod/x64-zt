#include <std_include.hpp>
#include "../include.hpp"
#include "gfximage.hpp"

#include <d3d9types.h>
#include <DirectXPackedVector.h>

#include <formats/images/image_compress.hpp>
#include <formats/archives/iwd.hpp>
#include <formats/images/iwi.hpp>
#include <iw6/assets/gfximage.hpp>
#include <utils/io.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace gfximage
	{
		namespace
		{
			constexpr pixel_layout pixel_layouts[] =
			{
				{D3DFMT_DXT1, DXGI_FORMAT_BC1_UNORM, pixel_type::copy, 4, 8, {}},
				{D3DFMT_DXT2, DXGI_FORMAT_BC2_UNORM, pixel_type::copy, 4, 16, {}},
				{D3DFMT_DXT3, DXGI_FORMAT_BC2_UNORM, pixel_type::copy, 4, 16, {}},
				{D3DFMT_DXT4, DXGI_FORMAT_BC3_UNORM, pixel_type::copy, 4, 16, {}},
				{D3DFMT_DXT5, DXGI_FORMAT_BC3_UNORM, pixel_type::copy, 4, 16, {}},
				{D3DFMT_A8, DXGI_FORMAT_A8_UNORM, pixel_type::copy, 1, 1, {}},

				{D3DFMT_R8G8B8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 3, {{{16, 8}, {8, 8}, {0, 8}, {}}}},
				{D3DFMT_A8R8G8B8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 4, {{{16, 8}, {8, 8}, {0, 8}, {24, 8}}}},
				{D3DFMT_X8R8G8B8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 4, {{{16, 8}, {8, 8}, {0, 8}, {}}}},
				{D3DFMT_A8B8G8R8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 4, {{{0, 8}, {8, 8}, {16, 8}, {24, 8}}}},
				{D3DFMT_X8B8G8R8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 4, {{{0, 8}, {8, 8}, {16, 8}, {}}}},
				{D3DFMT_R5G6B5, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{11, 5}, {5, 6}, {0, 5}, {}}}},
				{D3DFMT_X1R5G5B5, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{10, 5}, {5, 5}, {0, 5}, {}}}},
				{D3DFMT_A1R5G5B5, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{10, 5}, {5, 5}, {0, 5}, {15, 1}}}},
				{D3DFMT_A4R4G4B4, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{8, 4}, {4, 4}, {0, 4}, {12, 4}}}},
				{D3DFMT_X4R4G4B4, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{8, 4}, {4, 4}, {0, 4}, {}}}},
				{D3DFMT_R3G3B2, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 1, {{{5, 3}, {2, 3}, {0, 2}, {}}}},
				{D3DFMT_A8R3G3B2, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{5, 3}, {2, 3}, {0, 2}, {8, 8}}}},
				{D3DFMT_L8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 1, {{{0, 8}, {0, 8}, {0, 8}, {}}}},
				{D3DFMT_A8L8, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 2, {{{0, 8}, {0, 8}, {0, 8}, {8, 8}}}},
				{D3DFMT_A4L4, DXGI_FORMAT_R8G8B8A8_UNORM, pixel_type::unorm8, 1, 1, {{{0, 4}, {0, 4}, {0, 4}, {4, 4}}}},

				{D3DFMT_L16, DXGI_FORMAT_R16G16B16A16_UNORM, pixel_type::unorm16, 1, 2, {{{0, 16}, {0, 16}, {0, 16}, {}}}},
				{D3DFMT_G16R16, DXGI_FORMAT_R16G16B16A16_UNORM, pixel_type::unorm16, 1, 4, {{{0, 16}, {16, 16}, {}, {}}}},
				{D3DFMT_A16B16G16R16, DXGI_FORMAT_R16G16B16A16_UNORM, pixel_type::unorm16, 1, 8, {{{0, 16}, {16, 16}, {32, 16}, {48, 16}}}},
				{D3DFMT_A2B10G10R10, DXGI_FORMAT_R16G16B16A16_UNORM, pixel_type::unorm16, 1, 4, {{{0, 10}, {10, 10}, {20, 10}, {30, 2}}}},
				{D3DFMT_A2R10G10B10, DXGI_FORMAT_R16G16B16A16_UNORM, pixel_type::unorm16, 1, 4, {{{20, 10}, {10, 10}, {0, 10}, {30, 2}}}},

				{D3DFMT_V8U8, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::snorm, 1, 2, {{{0, 8}, {8, 8}, {}, {}}}},
				{D3DFMT_Q8W8V8U8, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::snorm, 1, 4, {{{0, 8}, {8, 8}, {16, 8}, {24, 8}}}},
				{D3DFMT_V16U16, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::snorm, 1, 4, {{{0, 16}, {16, 16}, {}, {}}}},
				{D3DFMT_Q16W16V16U16, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::snorm, 1, 8, {{{0, 16}, {16, 16}, {32, 16}, {48, 16}}}},

				{D3DFMT_R16F, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::half_float, 1, 2, {{{0, 16}, {}, {}, {}}}},
				{D3DFMT_G16R16F, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::half_float, 1, 4, {{{0, 16}, {16, 16}, {}, {}}}},
				{D3DFMT_A16B16G16R16F, DXGI_FORMAT_R16G16B16A16_FLOAT, pixel_type::copy, 1, 8, {}},
				{D3DFMT_R32F, DXGI_FORMAT_R32G32B32A32_FLOAT, pixel_type::full_float, 1, 4, {{{0, 32}, {}, {}, {}}}},
				{D3DFMT_G32R32F, DXGI_FORMAT_R32G32B32A32_FLOAT, pixel_type::full_float, 1, 8, {{{0, 32}, {32, 32}, {}, {}}}},
				{D3DFMT_A32B32G32R32F, DXGI_FORMAT_R32G32B32A32_FLOAT, pixel_type::copy, 1, 16, {}},
			};

			const pixel_layout* find_layout(const std::uint32_t format)
			{
				const auto layout = std::ranges::find(pixel_layouts, format, &pixel_layout::source_format);
				return layout == std::end(pixel_layouts) ? nullptr : &*layout;
			}

			std::uint32_t get_d3d_format(const ::iwi::GfxImageFileFormat iwi_format)
			{
				switch (iwi_format)
				{
				case ::iwi::IMG_FORMAT_BITMAP_RGBA:
					return D3DFMT_A8R8G8B8;
				case ::iwi::IMG_FORMAT_BITMAP_RGB:
					return D3DFMT_R8G8B8;
				case ::iwi::IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
					return D3DFMT_A8L8;
				case ::iwi::IMG_FORMAT_BITMAP_LUMINANCE:
					return D3DFMT_L8;
				case ::iwi::IMG_FORMAT_BITMAP_ALPHA:
					return D3DFMT_A8;
				case ::iwi::IMG_FORMAT_DXT1:
					return D3DFMT_DXT1;
				case ::iwi::IMG_FORMAT_DXT3:
					return D3DFMT_DXT3;
				case ::iwi::IMG_FORMAT_DXT5:
					return D3DFMT_DXT5;
				case ::iwi::IMG_FORMAT_A32B32G32R32F:
					return D3DFMT_A32B32G32R32F;
				default:
					return D3DFMT_UNKNOWN;
				}
			}

			std::uint32_t count_levels(const source_image& image)
			{
				return std::bit_width(std::bit_ceil(std::max({image.width, image.height, image.depth})));
			}

			std::size_t get_level_size(const source_image& image, const std::uint32_t level)
			{
				const auto get_blocks = [&](const std::uint32_t size)
				{
					return static_cast<std::size_t>((std::max(size >> level, 1u) + image.layout->block_dimension - 1) / image.layout->block_dimension);
				};
				return get_blocks(image.width) * get_blocks(image.height) * std::max(image.depth >> level, 1u) * image.layout->block_size;
			}

			std::size_t get_face_size(const source_image& image)
			{
				std::size_t size = 0;
				for (auto level = 0u; level < image.level_count; level++)
				{
					size += get_level_size(image, level);
				}
				return size;
			}

			bool read_zone_pixels(GfxImage* asset, source_image& image)
			{
				const auto load_def = asset->texture.loadDef.get();
				image.layout = find_layout(static_cast<std::uint32_t>(load_def->format));
				if (!image.layout)
				{
					ZONETOOL_WARNING("Image \"%s\": D3D format 0x%X is not supported", asset->name.get(), load_def->format);
					return false;
				}

				image.map_type = static_cast<zonetool::iw6::MapType>(asset->mapType);
				image.width = asset->width;
				image.height = asset->height;
				image.depth = std::max<std::uint32_t>(asset->depth, 1);
				image.face_count = image.map_type == zonetool::iw6::MAPTYPE_CUBE ? 6 : 1;
				image.level_count = load_def->flags & ::iwi::iwx::IMG_FLAG_NOMIPMAPS ? 1 : count_levels(image);

				const auto size = get_face_size(image) * image.face_count;
				if (size != static_cast<std::size_t>(load_def->resourceSize))
				{
					ZONETOOL_WARNING("Image \"%s\": the zone holds %d bytes, but the size and format need %zu", asset->name.get(), load_def->resourceSize, size);
					return false;
				}

				const auto data = reinterpret_cast<const std::uint8_t*>(&load_def->data[0]);
				image.pixels.assign(data, data + size);
				return true;
			}

			std::string read_image_file(const std::string& name)
			{
				const auto path = std::format("images/{}.iwi", name);
				auto data = iwd::read_file(path);
				if (!data.empty())
				{
					return data;
				}

				std::filesystem::path game_root = filesystem::get_zone_folder();
				while (game_root.has_relative_path() && !std::filesystem::exists(game_root / "main"))
				{
					game_root = game_root.parent_path();
				}

				for (const auto folder : {"main", "raw"})
				{
					if (utils::io::read_file((game_root / folder / path).string(), &data))
					{
						return data;
					}
				}
				return {};
			}

			bool read_file_pixels(const std::string& name, source_image& image)
			{
				const auto file = read_image_file(name);
				if (file.empty())
				{
					ZONETOOL_WARNING("Image \"%s\": the .iwi file was not found", name.data());
					return false;
				}

				auto file_image = ::iwi::read_image(name, {reinterpret_cast<const std::uint8_t*>(file.data()), file.size()});
				if (!file_image)
				{
					return false;
				}

				image.layout = find_layout(get_d3d_format(file_image->format));
				image.map_type = static_cast<zonetool::iw6::MapType>(file_image->map_type);
				image.width = file_image->width;
				image.height = file_image->height;
				image.depth = file_image->depth;
				image.face_count = file_image->face_count;
				image.level_count = file_image->level_count;
				image.pixels = std::move(file_image->pixels);
				return image.layout != nullptr;
			}

			float decode_snorm(const std::uint32_t value, const std::uint32_t bit_count)
			{
				const auto signed_value = static_cast<std::int32_t>(value << (32 - bit_count)) >> (32 - bit_count);
				return std::max(static_cast<float>(signed_value) / static_cast<float>((1 << (bit_count - 1)) - 1), -1.0f);
			}

			template <typename T, typename F>
			std::vector<std::uint8_t> convert_channels(const source_image& image, const T missing_value, const F& convert_channel)
			{
				const auto block_size = image.layout->block_size;
				const auto pixel_count = image.pixels.size() / block_size;
				std::vector<std::uint8_t> result(pixel_count * sizeof(T) * 4);
				for (std::size_t i = 0; i < pixel_count; i++)
				{
					std::uint64_t pixel = 0;
					std::memcpy(&pixel, &image.pixels[i * block_size], block_size);

					std::array<T, 4> values{};
					for (auto c = 0; c < 4; c++)
					{
						const auto& channel = image.layout->channels[c];
						const auto bits = static_cast<std::uint32_t>(pixel >> channel.offset & ((1ull << channel.count) - 1));
						values[c] = channel.count ? convert_channel(bits, channel.count) : missing_value;
					}
					std::memcpy(&result[i * sizeof(values)], values.data(), sizeof(values));
				}
				return result;
			}

			template <typename T>
			std::vector<std::uint8_t> convert_unorm(const source_image& image)
			{
				return convert_channels<T>(image, std::numeric_limits<T>::max(), [](const std::uint32_t value, const std::uint32_t bit_count)
				{
					const auto maximum = (1u << bit_count) - 1;
					return static_cast<T>((value * std::numeric_limits<T>::max() + maximum / 2) / maximum);
				});
			}

			std::vector<std::uint8_t> convert_pixels(const source_image& image)
			{
				constexpr auto half_one = DirectX::PackedVector::HALF{0x3C00};
				switch (image.layout->type)
				{
				case pixel_type::unorm8:
					return convert_unorm<std::uint8_t>(image);
				case pixel_type::unorm16:
					return convert_unorm<std::uint16_t>(image);
				case pixel_type::snorm:
					return convert_channels<DirectX::PackedVector::HALF>(image, half_one, [](const std::uint32_t value, const std::uint32_t bit_count)
					{
						return DirectX::PackedVector::XMConvertFloatToHalf(decode_snorm(value, bit_count));
					});
				case pixel_type::half_float:
					return convert_channels<DirectX::PackedVector::HALF>(image, half_one, [](const std::uint32_t value, std::uint32_t)
					{
						return static_cast<DirectX::PackedVector::HALF>(value);
					});
				case pixel_type::full_float:
					return convert_channels<float>(image, 1.0f, [](const std::uint32_t value, std::uint32_t)
					{
						return std::bit_cast<float>(value);
					});
				default:
					return image.pixels;
				}
			}

			DXGI_FORMAT get_cube_format(const DXGI_FORMAT format)
			{
				switch (format)
				{
				case DXGI_FORMAT_BC1_UNORM:
					return DXGI_FORMAT_BC6H_UF16;
				case DXGI_FORMAT_BC2_UNORM:
				case DXGI_FORMAT_BC3_UNORM:
				case DXGI_FORMAT_R8G8B8A8_UNORM:
					return DXGI_FORMAT_R16G16B16A16_FLOAT;
				default:
					return format;
				}
			}

			bool convert_cube(const source_image& image, const DXGI_FORMAT format, std::vector<std::uint8_t>& pixels)
			{
				DirectX::ScratchImage source;
				if (FAILED(source.InitializeCube(image.layout->target_format, image.width, image.height, 1, image.level_count)) || source.GetPixelsSize() != pixels.size())
				{
					return false;
				}
				std::memcpy(source.GetPixels(), pixels.data(), pixels.size());

				DirectX::ScratchImage result;
				const auto status = DirectX::IsCompressed(image.layout->target_format)
					? DirectX::Decompress(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R16G16B16A16_FLOAT, result)
					: DirectX::Convert(source.GetImages(), source.GetImageCount(), source.GetMetadata(), DXGI_FORMAT_R16G16B16A16_FLOAT, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, result);
				if (FAILED(status))
				{
					return false;
				}

				if (DirectX::IsCompressed(format))
				{
					auto compressed = image_compress::compress(result, format, DirectX::TEX_COMPRESS_DEFAULT);
					if (!compressed)
					{
						return false;
					}
					result = std::move(*compressed);
				}

				pixels.assign(result.GetPixels(), result.GetPixels() + result.GetPixelsSize());
				return true;
			}

			bool is_reflection_probe(const std::string_view name)
			{
				return name.starts_with("*reflection_probe");
			}

			DirectX::XMVECTOR XM_CALLCONV get_linear_color(DirectX::FXMVECTOR color)
			{
				switch (current_source_game())
				{
				case source_game::iw3:
					return DirectX::XMVectorPow(DirectX::XMVectorMultiply(color, DirectX::XMVectorSplatW(color)), DirectX::XMVectorReplicate(2.2f));
				case source_game::iw4:
					return DirectX::XMVectorMultiply(color, color);
				default:
					return DirectX::XMVectorScale(DirectX::XMVectorMultiply(color, color), 2.0f);
				}
			}

			void convert_reflection_probe(std::vector<std::uint8_t>& pixels)
			{
				const auto texels = reinterpret_cast<DirectX::PackedVector::XMHALF4*>(pixels.data());
				for (std::size_t i = 0; i < pixels.size() / sizeof(DirectX::PackedVector::XMHALF4); i++)
				{
					const auto color = get_linear_color(DirectX::PackedVector::XMLoadHalf4(&texels[i]));
					DirectX::PackedVector::XMStoreHalf4(&texels[i], DirectX::XMVectorSetW(color, 1.0f));
				}
			}

			bool is_secondary_lightmap(const std::string_view name)
			{
				return name.starts_with("*lightmap") && name.ends_with("_secondary");
			}

			void shrink_falloff_row(std::vector<std::uint8_t>& pixels, const std::uint32_t width)
			{
				const auto scale = 1024u / 512u; // lookup units (iw6 0x1405CC39F, iw5 0x663B6B)
				for (auto x = 0u; x < width; x++)
				{
					for (auto channel = 0u; channel < 4; channel++)
					{
						auto sum = scale / 2;
						for (auto i = 0u; i < scale; i++)
						{
							sum += pixels[std::min(x * scale + i, width - 1) * 4 + channel];
						}
						pixels[x * 4 + channel] = static_cast<std::uint8_t>(sum / scale);
					}
				}
			}

			unsigned char convert_semantic(const unsigned char semantic)
			{
				return semantic == TS_DISPLACEMENT_MAP ? static_cast<unsigned char>(zonetool::iw6::TS_DISPLACEMENT_MAP) : semantic;
			}
		}

		zonetool::iw6::GfxImage* convert(GfxImage* asset, utils::memory::allocator& allocator)
		{
			const auto is_in_zone = asset->texture.loadDef && asset->texture.loadDef->resourceSize;

			source_image image{};
			if (is_in_zone ? !read_zone_pixels(asset, image) : !read_file_pixels(asset->name.get(), image))
			{
				return nullptr;
			}

			auto pixels = convert_pixels(image);
			auto format = image.layout->target_format;
			if (image.map_type == zonetool::iw6::MAPTYPE_CUBE)
			{
				const auto is_probe = is_reflection_probe(asset->name.get());
				format = is_probe ? DXGI_FORMAT_R16G16B16A16_FLOAT : get_cube_format(format); // srgb view otherwise (0x1405E45F0)
				if (format != image.layout->target_format && !convert_cube(image, format, pixels))
				{
					ZONETOOL_WARNING("Image \"%s\": the cube cannot be converted", asset->name.get());
					return nullptr;
				}

				if (is_probe)
				{
					convert_reflection_probe(pixels);
				}
			}

			if (is_secondary_lightmap(asset->name.get()) && format == DXGI_FORMAT_R8G8B8A8_UNORM)
			{
				shrink_falloff_row(pixels, image.width);
			}

			const auto new_asset = allocator.allocate<zonetool::iw6::GfxImage>();
			new_asset->name = get_target_name<zonetool::iw6::GfxImage>(asset->name.get(), allocator);
			new_asset->imageFormat = format;
			new_asset->mapType = image.map_type;
			new_asset->semantic = convert_semantic(asset->semantic);
			new_asset->category = is_in_zone ? asset->category : static_cast<unsigned char>(zonetool::iw6::IMG_CATEGORY_LOAD_FROM_FILE);
			new_asset->flags = image.level_count == 1 ? 2 : 0;
			new_asset->dataLen1 = static_cast<unsigned int>(pixels.size());
			new_asset->dataLen2 = new_asset->dataLen1;
			new_asset->width = static_cast<unsigned short>(image.width);
			new_asset->height = static_cast<unsigned short>(image.height);
			new_asset->depth = static_cast<unsigned short>(image.depth);
			new_asset->numElements = 1;
			new_asset->levelCount = static_cast<unsigned char>(image.level_count);
			new_asset->streamed = false;
			new_asset->pixelData = allocator.allocate_array<unsigned char>(pixels.size());
			std::memcpy(new_asset->pixelData, pixels.data(), pixels.size());

			return new_asset;
		}

		void dump(GfxImage* asset)
		{
			if (asset->semantic == TS_WATER_MAP)
			{
				return;
			}

			utils::memory::allocator allocator;
			if (const auto converted_asset = convert(asset, allocator))
			{
				zonetool::iw6::gfx_image::dump(converted_asset);
			}
		}
	}
}
