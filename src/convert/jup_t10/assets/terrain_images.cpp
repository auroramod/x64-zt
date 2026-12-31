#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_data.hpp"

#include <parallel.hpp>

#include <DirectXTex.h>

namespace zonetool::jup::converter::t10::terrain_data
{
	namespace target = zonetool::t10;

	namespace
	{
		constexpr auto texture_border = 4u;
		constexpr auto texture_resolution = tile_resolution + texture_border * 2;
		constexpr auto base_level_count = 3u;

		using texel = std::array<unsigned char, 4>;

		struct texture
		{
			const GfxImage* image;
			std::string source;
			grid<texel> texels;
			std::string blocks;
		};

		void check(const HRESULT result)
		{
			if (FAILED(result))
			{
				throw std::runtime_error(std::format("DirectXTex error {:08X}", static_cast<unsigned int>(result)));
			}
		}

		grid<texel> decode_texture(const texture& source)
		{
			DirectX::Image image{};
			image.width = source.image->width;
			image.height = source.image->height;
			image.format = DXGI_FORMAT_BC1_UNORM;
			check(DirectX::ComputePitch(image.format, image.width, image.height, image.rowPitch, image.slicePitch));
			if (source.source.size() < image.slicePitch)
			{
				throw std::runtime_error(std::format("terrain image {:016X} is too small", source.image->name.value));
			}

			image.pixels = reinterpret_cast<std::uint8_t*>(const_cast<char*>(source.source.data()));
			DirectX::ScratchImage decoded;
			check(DirectX::Decompress(image, DXGI_FORMAT_R8G8B8A8_UNORM, decoded));
			grid<texel> result{.width = image.width};
			result.values.resize(image.width * image.height);
			for (std::size_t y = 0; y < image.height; y++)
			{
				std::memcpy(&result.values[y * image.width], decoded.GetPixels() + y * decoded.GetImages()->rowPitch, image.width * sizeof(texel));
			}
			return result;
		}

		grid<texel> resize_texture(const grid<texel>& source)
		{
			const auto source_inner = static_cast<float>(source.width - texture_border * 2);
			const auto get_position = [&](const unsigned int texel_index)
			{
				return (static_cast<float>(texel_index) + 0.5f - texture_border) / tile_resolution * source_inner + texture_border - 0.5f;
			};

			grid<texel> result{.width = texture_resolution};
			result.values.reserve(texture_resolution * texture_resolution);
			for (auto y = 0u; y < texture_resolution; y++)
			{
				const auto row = std::floor(get_position(y));
				const auto row_weight = get_position(y) - row;
				for (auto x = 0u; x < texture_resolution; x++)
				{
					const auto column = std::floor(get_position(x));
					const auto column_weight = get_position(x) - column;
					const auto left = static_cast<int>(column);
					const auto top = static_cast<int>(row);
					const std::array corners{source.at(left, top), source.at(left + 1, top), source.at(left, top + 1), source.at(left + 1, top + 1)};
					texel value{0, 0, 0, 0xFF};
					for (auto channel = 0; channel < 3; channel++)
					{
						value[channel] = static_cast<unsigned char>(std::lround(std::lerp(
							std::lerp(static_cast<float>(corners[0][channel]), static_cast<float>(corners[1][channel]), column_weight),
							std::lerp(static_cast<float>(corners[2][channel]), static_cast<float>(corners[3][channel]), column_weight), row_weight)));
					}
					result.values.push_back(value);
				}
			}
			return result;
		}

		std::string compress_texture(const grid<texel>& source)
		{
			DirectX::Image image{};
			image.width = source.width;
			image.height = source.height();
			image.format = DXGI_FORMAT_R8G8B8A8_UNORM;
			check(DirectX::ComputePitch(image.format, image.width, image.height, image.rowPitch, image.slicePitch));
			image.pixels = reinterpret_cast<std::uint8_t*>(const_cast<texel*>(source.values.data()));
			DirectX::ScratchImage compressed;
			check(DirectX::Compress(image, DXGI_FORMAT_BC1_UNORM, DirectX::TEX_COMPRESS_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, compressed));
			return {reinterpret_cast<const char*>(compressed.GetPixels()), compressed.GetPixelsSize()};
		}

		class texture_cache
		{
		public:
			void add(const GfxImage* image)
			{
				if (!image || !this->indices_.try_emplace(image, this->textures_.size()).second)
				{
					return;
				}
				if (image->format != GFX_PF_BC1 && image->format != GFX_PF_BC1_SRGB)
				{
					throw std::runtime_error(std::format("terrain image {:016X} has pixel format {}", image->name.value, image->format));
				}
				auto data = read_image(image);
				if (!data)
				{
					throw std::runtime_error(std::format("terrain image {:016X} is not on disk", image->name.value));
				}
				this->textures_.push_back({.image = image, .source = std::move(*data)});
			}

			void convert(const std::unordered_set<const GfxImage*>& base_images)
			{
				std::mutex mutex;
				std::exception_ptr error;
				parallel::for_each(this->textures_.size(), 8, [&](const std::size_t begin, const std::size_t end)
				{
					try
					{
						for (auto i = begin; i < end; i++)
						{
							auto& texture = this->textures_[i];
							auto texels = resize_texture(decode_texture(texture));
							texture.source.clear();
							if (base_images.contains(texture.image))
							{
								texture.texels = std::move(texels);
							}
							else
							{
								texture.blocks = compress_texture(texels);
							}
						}
					}
					catch (...)
					{
						std::lock_guard lock(mutex);
						error = std::current_exception();
					}
				});
				if (error)
				{
					std::rethrow_exception(error);
				}
			}

			const texture& get(const GfxImage* image) const
			{
				return this->textures_[this->indices_.at(image)];
			}

		private:
			std::vector<texture> textures_;
			std::unordered_map<const GfxImage*, std::size_t> indices_;
		};

		grid<texel> make_base_level(const StTerrainImageGroup& group, const unsigned int slot, const unsigned int level, const texture_cache& textures)
		{
			const auto tiles_per_side = 1u << level;
			grid<texel> result{.width = tiles_per_side * tile_resolution};
			result.values.resize(result.width * result.width);
			for (auto tile = 0u; tile < tiles_per_side * tiles_per_side; tile++)
			{
				const auto* image = group.sets[level_offset(level) + tile].images[slot];
				if (!image)
				{
					continue;
				}

				const auto& source = textures.get(image).texels;
				const auto left = tile % tiles_per_side * tile_resolution;
				const auto top = tile / tiles_per_side * tile_resolution;
				for (auto y = 0u; y < tile_resolution; y++)
				{
					const auto row = source.values.begin() + (y + texture_border) * source.width + texture_border;
					std::copy_n(row, tile_resolution, result.values.begin() + (top + y) * result.width + left);
				}
			}
			return result;
		}

		target::GfxImage* dump_base_image(const std::uint64_t name, const StTerrainImageGroup& group, const unsigned int slot, const target::GfxPixelFormat format,
			const texture_cache& textures, utils::memory::allocator& allocator)
		{
			std::string pixels;
			for (auto level = base_level_count; level-- > 0;)
			{
				pixels += compress_texture(make_base_level(group, slot, level, textures));
			}

			target::GfxImage image{};
			image.name.value = name;
			image.flags = static_cast<target::GfxImageFlags>(target::IMG_FLAG_MAPTYPE_2D | target::IMG_FLAG_NOPICMIP);
			image.totalSize = static_cast<unsigned int>(pixels.size());
			image.width = static_cast<unsigned short>(tile_resolution << (base_level_count - 1));
			image.height = image.width;
			image.depth = 1;
			image.numElements = 1;
			image.format = static_cast<unsigned char>(format);
			image.unknown2B = 0x1D;
			image.levelCount = base_level_count;
			image.unknown2D = 8;
			image.pixels.residentData = pixels.data();
			target::gfx_image::dump(&image);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_IMAGE), target::get_asset_name(target::ASSET_TYPE_IMAGE, &image));
			return name_reference<target::GfxImage>(name, allocator);
		}
	}

	void convert_image_group(const StTerrainImageGroup& source, target::StTerrainImageGroup& result, utils::memory::allocator& allocator)
	{
		constexpr std::array<std::uint64_t, 3> base_image_names{0x3305c5093cb97830, 0x3305c6093cb979e3, 0x3305c7093cb97b96};
		constexpr std::array formats{target::GFX_PF_BC1_SRGB, target::GFX_PF_BC1, target::GFX_PF_BC1};
		constexpr auto base_set_count = level_offset(base_level_count);
		if (source.setCount < base_set_count)
		{
			throw std::runtime_error(std::format("{} terrain image sets", source.setCount));
		}

		texture_cache textures;
		std::unordered_set<const GfxImage*> base_images;
		for (auto i = 0u; i < source.setCount; i++)
		{
			for (auto slot = 0u; slot < formats.size(); slot++)
			{
				textures.add(source.sets[i].images[slot]);
				if (i < base_set_count)
				{
					base_images.emplace(source.sets[i].images[slot]);
				}
			}
		}
		textures.convert(base_images);

		result.setCount = source.setCount;
		result.sets = allocator.allocate_array<target::StTerrainBlobSet>(source.setCount);
		result.unknown2C = 0xFF;
		if (source.image)
		{
			result.image = name_reference<target::GfxImage>(source.image->name.value, allocator);
		}

		for (auto slot = 0u; slot < formats.size(); slot++)
		{
			result.images[slot] = dump_base_image(base_image_names[slot], source, slot, formats[slot], textures, allocator);
			std::unordered_map<const GfxImage*, target::DataBlob*> blobs;
			for (auto i = base_set_count; i < source.setCount; i++)
			{
				const auto* image = source.sets[i].images[slot];
				if (!image)
				{
					continue;
				}

				const auto& data = textures.get(image);
				auto& blob = blobs[image];
				if (!blob)
				{
					blob = make_texture_blob(data.blocks.empty() ? compress_texture(data.texels) : data.blocks, texture_resolution, formats[slot], false, allocator);
				}
				result.sets[i].blobs[slot] = blob;
			}
		}
	}
}
