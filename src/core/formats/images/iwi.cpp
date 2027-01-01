#include <std_include.hpp>
#include "iwi.hpp"
#include "iwi_wavelet.hpp"

#include "../../zonetool.hpp"

#include "s3tc.hpp"

#pragma warning( push )
#pragma warning( disable : 4459 )
#include <DirectXTex.h>
#pragma warning( pop )

#include <utils/string.hpp>

using namespace zonetool;

namespace iwi
{
	namespace
	{
		std::string clean_name(const std::string& name)
		{
			auto new_name = name;
			std::replace(new_name.begin(), new_name.end(), '*', '_');
			return new_name;
		}

		DXGI_FORMAT dxgi_format_from_iwi(const GfxImageFileFormat format)
		{
			switch (format)
			{
			case IMG_FORMAT_DXT1:
				return DXGI_FORMAT_BC1_UNORM;
			case IMG_FORMAT_DXT3:
				return DXGI_FORMAT_BC2_UNORM;
			case IMG_FORMAT_DXT5:
				return DXGI_FORMAT_BC3_UNORM;
			case IMG_FORMAT_BITMAP_RGBA:
			case IMG_FORMAT_BITMAP_RGB:
			case IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
			case IMG_FORMAT_BITMAP_LUMINANCE:
			case IMG_FORMAT_WAVELET_RGBA:
			case IMG_FORMAT_WAVELET_RGB:
			case IMG_FORMAT_WAVELET_LUMINANCE_ALPHA:
			case IMG_FORMAT_WAVELET_LUMINANCE:
				return DXGI_FORMAT_R8G8B8A8_UNORM;
			case IMG_FORMAT_BITMAP_ALPHA:
			case IMG_FORMAT_WAVELET_ALPHA:
				return DXGI_FORMAT_A8_UNORM;
			case IMG_FORMAT_A32B32G32R32F:
				return DXGI_FORMAT_R32G32B32A32_FLOAT;
			default:
				return DXGI_FORMAT_UNKNOWN;
			}
		}

		bool is_bitmap_format(const GfxImageFileFormat format)
		{
			return format >= IMG_FORMAT_BITMAP_RGBA && format <= IMG_FORMAT_BITMAP_ALPHA;
		}

		bool is_wavelet_format(const GfxImageFileFormat format)
		{
			return format >= IMG_FORMAT_WAVELET_RGBA && format <= IMG_FORMAT_WAVELET_ALPHA;
		}

		// IMG_FORMAT_WAVELET_* mirror IMG_FORMAT_BITMAP_* with the same channel layout
		GfxImageFileFormat wavelet_to_bitmap_format(const GfxImageFileFormat format)
		{
			return static_cast<GfxImageFileFormat>(format - (IMG_FORMAT_WAVELET_RGBA - IMG_FORMAT_BITMAP_RGBA));
		}

		unsigned int bitmap_channel_count(const GfxImageFileFormat format)
		{
			switch (format)
			{
			case IMG_FORMAT_BITMAP_RGBA:
				return 4;
			case IMG_FORMAT_BITMAP_RGB:
				return 3;
			case IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
				return 2;
			default:
				return 1;
			}
		}

		unsigned int count_mipmaps(const unsigned int width, const unsigned int height, const unsigned int depth)
		{
			unsigned int count = 1;
			for (unsigned int res = 1; res < width || res < height || res < depth; res *= 2)
			{
				++count;
			}
			return count;
		}

		std::size_t get_level_size(const image_data& image, const unsigned int level)
		{
			const unsigned int width = std::max(1u, image.width >> level);
			const unsigned int height = std::max(1u, image.height >> level);
			const std::size_t depth = std::max(1u, image.depth >> level);

			switch (image.format)
			{
			case IMG_FORMAT_DXT1:
				return depth * CompressedBlockSizeDXT1(width, height);
			case IMG_FORMAT_DXT3:
			case IMG_FORMAT_DXT5:
				return depth * CompressedBlockSizeDXT5(width, height); // dxt3 and dxt5 both use 16 bytes per 4x4 block
			case IMG_FORMAT_A32B32G32R32F:
				return depth * width * height * sizeof(float[4]);
			default:
				return depth * width * height * bitmap_channel_count(image.format);
			}
		}

		std::size_t get_face_size(const image_data& image)
		{
			std::size_t size = 0;
			for (unsigned int level = 0; level < image.level_count; level++)
			{
				size += get_level_size(image, level);
			}
			return size;
		}

		MapType get_map_type(const iwx::GfxImageFlags flags)
		{
			switch (flags & iwx::IMG_FLAG_MAPTYPE_MASK)
			{
			case iwx::IMG_FLAG_MAPTYPE_CUBE:
				return MAPTYPE_CUBE;
			case iwx::IMG_FLAG_MAPTYPE_3D:
				return MAPTYPE_3D;
			case iwx::IMG_FLAG_MAPTYPE_1D:
				return MAPTYPE_1D;
			default:
				return MAPTYPE_2D;
			}
		}

		std::vector<std::uint8_t> reorder_levels(const image_data& image, const std::span<const std::uint8_t> data)
		{
			const auto face_size = get_face_size(image);
			if (data.size() != face_size * image.face_count)
			{
				return {};
			}

			std::vector<std::uint8_t> pixels(data.size());
			std::size_t source_offset = data.size();
			std::size_t level_offset = 0;
			for (unsigned int level = 0; level < image.level_count; level++)
			{
				const auto level_size = get_level_size(image, level);
				source_offset -= level_size * image.face_count;
				for (unsigned int face = 0; face < image.face_count; face++)
				{
					std::memcpy(&pixels[face * face_size + level_offset], &data[source_offset + face * level_size], level_size);
				}
				level_offset += level_size;
			}
			return pixels;
		}

		bool convert_header(const std::string& name, const std::span<const std::uint8_t> bytes, iwx::GfxImageFileHeader& header)
		{
			if (bytes.size() < 4 || std::memcmp(bytes.data(), "IWi", 3) != 0)
			{
				ZONETOOL_ERROR("\"%s.iwi\" is not a valid IWI file", name.data());
				return false;
			}

			const auto version = bytes[3];
			switch (version)
			{
			case 8: // iw4
			case 9: // iw5, codo
			{
				if (bytes.size() < sizeof(iw5::GfxImageFileHeader))
				{
					ZONETOOL_ERROR("IWI file \"%s.iwi\" is too small", name.data());
					return false;
				}

				const auto* iwi_header = reinterpret_cast<const iw5::GfxImageFileHeader*>(bytes.data());

				// the map type bits use the same encoding as iwx
				std::uint32_t flags = iwi_header->flags & iw5::IMG_FLAG_MAPTYPE_MASK;
				const auto convert_flag = [&](const iw5::GfxImageFlags iwi_flag, const iwx::GfxImageFlags iwx_flag)
				{
					if ((iwi_header->flags & iwi_flag) != 0)
					{
						flags |= iwx_flag;
					}
				};
				convert_flag(iw5::IMG_FLAG_NOPICMIP, iwx::IMG_FLAG_NOPICMIP);
				convert_flag(iw5::IMG_FLAG_NOMIPMAPS, iwx::IMG_FLAG_NOMIPMAPS);
				convert_flag(iw5::IMG_FLAG_STREAMING, iwx::IMG_FLAG_STREAMING);
				convert_flag(iw5::IMG_FLAG_LEGACY_NORMALS, iwx::IMG_FLAG_LEGACY_NORMALS);
				convert_flag(iw5::IMG_FLAG_CLAMP_U, iwx::IMG_FLAG_CLAMP_U);
				convert_flag(iw5::IMG_FLAG_CLAMP_V, iwx::IMG_FLAG_CLAMP_V);
				convert_flag(iw5::IMG_FLAG_NORMALMAP, iwx::IMG_FLAG_NORMALMAP);

				header.format = iwi_header->format;
				header.flags = static_cast<iwx::GfxImageFlags>(flags);
				std::memcpy(&header.dimensions, &iwi_header->dimensions, sizeof(header.dimensions));
				std::memcpy(&header.fileSizeForPicmip, &iwi_header->fileSizeForPicmip, sizeof(header.fileSizeForPicmip));
				header.size = sizeof(iw5::GfxImageFileHeader);
				return true;
			}
			case 6: // iw3
			{
				if (bytes.size() < sizeof(iw3::GfxImageFileHeader))
				{
					ZONETOOL_ERROR("IWI file \"%s.iwi\" is too small", name.data());
					return false;
				}

				const auto* iwi_header = reinterpret_cast<const iw3::GfxImageFileHeader*>(bytes.data());

				std::uint32_t flags = 0;
				const auto convert_flag = [&](const iw3::GfxImageFlags iwi_flag, const iwx::GfxImageFlags iwx_flag)
				{
					if ((iwi_header->flags & iwi_flag) != 0)
					{
						flags |= iwx_flag;
					}
				};
				convert_flag(iw3::IMG_FLAG_NOPICMIP, iwx::IMG_FLAG_NOPICMIP);
				convert_flag(iw3::IMG_FLAG_NOMIPMAPS, iwx::IMG_FLAG_NOMIPMAPS);
				convert_flag(iw3::IMG_FLAG_CUBEMAP, iwx::IMG_FLAG_MAPTYPE_CUBE);
				convert_flag(iw3::IMG_FLAG_VOLMAP, iwx::IMG_FLAG_MAPTYPE_3D);
				convert_flag(iw3::IMG_FLAG_STREAMING, iwx::IMG_FLAG_STREAMING);
				convert_flag(iw3::IMG_FLAG_LEGACY_NORMALS, iwx::IMG_FLAG_LEGACY_NORMALS);
				convert_flag(iw3::IMG_FLAG_CLAMP_U, iwx::IMG_FLAG_CLAMP_U);
				convert_flag(iw3::IMG_FLAG_CLAMP_V, iwx::IMG_FLAG_CLAMP_V);

				header.format = iwi_header->format;
				header.flags = static_cast<iwx::GfxImageFlags>(flags);
				std::memcpy(&header.dimensions, &iwi_header->dimensions, sizeof(header.dimensions));
				std::memcpy(&header.fileSizeForPicmip, &iwi_header->fileSizeForPicmip, sizeof(header.fileSizeForPicmip));
				header.size = sizeof(iw3::GfxImageFileHeader);
				return true;
			}
			default:
				ZONETOOL_ERROR("Unknown IWI version (%i) for image \"%s.iwi\"", static_cast<int>(version), name.data());
				return false;
			}
		}

		// expands bgr(a)-ordered channel data into rgba8 (or copies a8 through)
		void convert_bitmap_pixels(const GfxImageFileFormat format, const std::uint8_t* src, std::uint8_t* dst,
			const std::size_t pixel_count)
		{
			const unsigned int src_channels = bitmap_channel_count(format);

			switch (format)
			{
			case IMG_FORMAT_BITMAP_RGBA:
			case IMG_FORMAT_BITMAP_RGB:
				for (std::size_t i = 0; i < pixel_count; i++, src += src_channels, dst += 4)
				{
					dst[0] = src[2];
					dst[1] = src[1];
					dst[2] = src[0];
					dst[3] = src_channels == 4 ? src[3] : 255ui8;
				}
				break;
			case IMG_FORMAT_BITMAP_LUMINANCE_ALPHA:
			case IMG_FORMAT_BITMAP_LUMINANCE:
				for (std::size_t i = 0; i < pixel_count; i++, src += src_channels, dst += 4)
				{
					dst[0] = src[0];
					dst[1] = src[0];
					dst[2] = src[0];
					dst[3] = src_channels == 2 ? src[1] : 255ui8;
				}
				break;
			case IMG_FORMAT_BITMAP_ALPHA:
			default:
				std::memcpy(dst, src, pixel_count);
				break;
			}
		}
	}

	bool read_header(const std::string& name, const std::span<const std::uint8_t> bytes, iwx::GfxImageFileHeader& header)
	{
		return convert_header(name, bytes, header);
	}

	std::optional<image_data> read_image(const std::string& name, const std::span<const std::uint8_t> bytes)
	{
		iwx::GfxImageFileHeader header{};
		if (!convert_header(name, bytes, header))
		{
			return {};
		}

		if (dxgi_format_from_iwi(header.format) == DXGI_FORMAT_UNKNOWN)
		{
			ZONETOOL_ERROR("IWI format (%d) is not supported for image \"%s.iwi\"", header.format, name.data());
			return {};
		}

		const auto is_wavelet = is_wavelet_format(header.format);

		image_data image{};
		image.format = is_wavelet ? wavelet_to_bitmap_format(header.format) : header.format;
		image.flags = header.flags;
		image.map_type = get_map_type(header.flags);
		image.width = static_cast<std::uint16_t>(header.dimensions[0]);
		image.height = static_cast<std::uint16_t>(header.dimensions[1]);
		image.depth = std::max<unsigned int>(1, static_cast<std::uint16_t>(header.dimensions[2]));
		image.face_count = image.map_type == MAPTYPE_CUBE ? 6 : 1;
		image.level_count = (header.flags & iwx::IMG_FLAG_NOMIPMAPS) == 0 ? count_mipmaps(image.width, image.height, image.depth) : 1;

		const auto data = bytes.subspan(header.size);
		if (!is_wavelet)
		{
			image.pixels = reorder_levels(image, data);
		}
		else if (image.map_type == MAPTYPE_2D)
		{
			image.pixels = wavelet::decode_levels(data.data(), data.size(), image.width, image.height,
				bitmap_channel_count(image.format), image.level_count);
		}

		if (image.pixels.empty())
		{
			ZONETOOL_ERROR("The data of IWI file \"%s.iwi\" does not match its size and format", name.data());
			return {};
		}

		return image;
	}

	bool fixup_normal_map(GfxImage* image)
	{
		if (image == nullptr || image->pixelData == nullptr)
		{
			return false;
		}

		const auto* name = image->name;

		if (image->imageFormat != DXGI_FORMAT_BC3_UNORM)
		{
			ZONETOOL_FATAL("Normalmap has to be in a compressed format! (%s)", name);
		}

		const unsigned int width = image->width;
		const unsigned int height = image->height;
		const unsigned int total_size = image->dataLen;
		const unsigned int level_count = std::max(1u, static_cast<unsigned int>(image->levelCount));

		std::vector<std::uint8_t> new_pixels(total_size);

		// dxt5 and bc5 both use 16 bytes per 4x4 block, so the converted data has the same size and layout.
		// mip levels are stored largest to smallest after parsing; cube maps repeat the mip chain once per face.
		unsigned int data_offset = 0;
		for (unsigned int i = 0; data_offset < total_size; i++)
		{
			const unsigned int level = i % level_count;
			const unsigned int w = std::max(1u, width >> level);
			const unsigned int h = std::max(1u, height >> level);

			const unsigned int compressed_size = CompressedBlockSizeDXT5(w, h);
			if (data_offset + compressed_size > total_size)
			{
				ZONETOOL_FATAL("Something went horribly wrong converting normalmap \"%s\"", name);
			}

			// decompress the level; block decompression writes whole rows of 4x4 blocks,
			// so pad the buffer height to the next multiple of 4
			const unsigned int padded_height = (h + 3) & ~3u;
			std::vector<std::uint8_t> rgba(4 * w * padded_height);
			BlockDecompressImageDXT5(w, h, image->pixelData + data_offset, reinterpret_cast<unsigned int*>(rgba.data()));

			// dxt5 normal maps store the normal in (g, a); bc5 expects it in (r, g)
			for (unsigned int pixel = 0; pixel < 4 * w * h; pixel += 4)
			{
				const auto x = rgba[pixel + 1];
				const auto y = rgba[pixel + 3];

				rgba[pixel + 0] = x;
				rgba[pixel + 1] = y;
				rgba[pixel + 2] = 128ui8;
				rgba[pixel + 3] = 255ui8;
			}

			DirectX::Image dx_image{};
			dx_image.width = w;
			dx_image.height = h;
			dx_image.format = DXGI_FORMAT_R8G8B8A8_UNORM;
			dx_image.pixels = rgba.data();
			DirectX::ComputePitch(dx_image.format, dx_image.width, dx_image.height, dx_image.rowPitch, dx_image.slicePitch);

			DirectX::ScratchImage compressed{};
			if (FAILED(DirectX::Compress(dx_image, DXGI_FORMAT_BC5_SNORM, DirectX::TEX_COMPRESS_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, compressed)))
			{
				ZONETOOL_FATAL("Failed to compress normalmap \"%s\" to BC5", name);
			}

			assert(compressed.GetPixelsSize() == compressed_size);
			std::memcpy(new_pixels.data() + data_offset, compressed.GetPixels(), compressed_size);

			data_offset += compressed_size;
		}

		std::memcpy(image->pixelData, new_pixels.data(), total_size);
		image->imageFormat = DXGI_FORMAT_BC5_SNORM;

		return true;
	}

	GfxImage* parse_iwi(const std::string& name, void* mem, GfxImage* image, [[maybe_unused]] bool is_normal_map)
	{
		if (image == nullptr)
		{
			return nullptr;
		}

		auto* memory = reinterpret_cast<zone_memory*>(mem);

		const auto path = utils::string::va("images\\%s.iwi", clean_name(name).data());
		auto file = filesystem::file(path);
		file.open("rb");
		if (!file.get_fp())
		{
			return nullptr;
		}

		const auto bytes = file.read_bytes(file.size());
		file.close();

		const auto source = read_image(name, bytes);
		if (!source)
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing IWI image \"%s\", version (%i)", name.data(), static_cast<int>(bytes[3]));

		if (source->map_type != MAPTYPE_2D && source->map_type != MAPTYPE_CUBE)
		{
			ZONETOOL_ERROR("%s IWI files are not supported yet! (%s.iwi)", source->map_type == MAPTYPE_3D ? "3D" : "1D", name.data());
			return nullptr;
		}

		const auto is_expanded = is_bitmap_format(source->format) && source->format != IMG_FORMAT_BITMAP_ALPHA;
		const auto pixel_count = source->pixels.size() / bitmap_channel_count(source->format);

		image->name = memory->duplicate_string(name);
		image->imageFormat = dxgi_format_from_iwi(source->format);
		image->mapType = source->map_type;
		image->flags = source->flags;
		image->width = static_cast<unsigned short>(source->width);
		image->height = static_cast<unsigned short>(source->height);
		image->depth = static_cast<unsigned short>(source->depth);
		image->numElements = 1;
		image->levelCount = static_cast<unsigned char>(source->level_count);
		image->dataLen = static_cast<unsigned int>(is_expanded ? 4 * pixel_count : source->pixels.size());
		image->pixelData = memory->allocate<unsigned char>(image->dataLen);
		convert_bitmap_pixels(source->format, source->pixels.data(), image->pixelData, pixel_count);
		return image;
	}
}
