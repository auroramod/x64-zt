#include <std_include.hpp>
#include "../include.hpp"
#include "water.hpp"

#include <iw6/assets/gfximage.hpp>
#include <utils/cryptography.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace water
	{
		namespace
		{
			std::string get_image_name(const water_t* asset, const std::size_t count)
			{
				std::string data = std::format("{}x{}", asset->M, asset->N);
				data.append(reinterpret_cast<const char*>(asset->H0.get()), count * sizeof(complex_s));
				data.append(reinterpret_cast<const char*>(asset->wTerm.get()), count * sizeof(float));
				const auto hash = utils::string::to_lower(utils::cryptography::sha1::compute(data, true)).substr(0, 8);
				return std::format("{}_{}", asset->image->name.get(), hash);
			}

			zonetool::iw6::GfxImage* create_image(const water_t* asset, const std::string& name, utils::memory::allocator& allocator)
			{
				const auto image = allocator.allocate<zonetool::iw6::GfxImage>();
				image->name = allocator.duplicate_string(name);
				image->imageFormat = DXGI_FORMAT_R8_UNORM;
				image->mapType = zonetool::iw6::MAPTYPE_2D;
				image->semantic = zonetool::iw6::TS_WATER_MAP;
				image->category = zonetool::iw6::IMG_CATEGORY_WATER;
				image->dataLen1 = 1;
				image->dataLen2 = 1;
				image->width = static_cast<unsigned short>(asset->M);
				image->height = static_cast<unsigned short>(asset->N);
				image->depth = 1;
				image->numElements = 1;
				image->pixelData = allocator.allocate_array<unsigned char>(1);
				return image;
			}
		}

		zonetool::iw6::water_t* convert(const water_t* asset, utils::memory::allocator& allocator)
		{
			const auto count = static_cast<std::size_t>(asset->M) * asset->N;
			if (count > 64 * 64) // 0x14061F320
			{
				throw std::runtime_error(std::format("water map \"{}\" is too large ({}x{})", asset->image->name.get(), asset->M, asset->N));
			}

			const auto new_asset = allocator.allocate<zonetool::iw6::water_t>();
			new_asset->writable.floatTime = asset->writable.floatTime;
			new_asset->H0X = allocator.allocate_array<float>(count);
			new_asset->H0Y = allocator.allocate_array<float>(count);
			new_asset->wTerm = allocator.allocate_array<float>(count);
			for (std::size_t i = 0; i < count; i++)
			{
				new_asset->H0X[i] = asset->H0[i].real;
				new_asset->H0Y[i] = asset->H0[i].imag;
				new_asset->wTerm[i] = asset->wTerm[i];
			}

			new_asset->M = asset->M;
			new_asset->N = asset->N;
			new_asset->Lx = asset->Lx;
			new_asset->Lz = asset->Lz;
			new_asset->gravity = asset->gravity;
			new_asset->windvel = asset->windvel;
			std::ranges::copy(asset->winddir, new_asset->winddir);
			new_asset->amplitude = asset->amplitude;

			const auto name = get_image_name(asset, count);
			new_asset->image = create_image(asset, name, allocator);
			new_asset->image->levelCount = 0; // full mip chain
			new_asset->stagingImage = create_image(asset, name + "_staging", allocator);
			new_asset->stagingImage->levelCount = 1;
			new_asset->stagingImage->flags = zonetool::iw6::IMAGE_FLAG_STAGING;
			return new_asset;
		}

		void dump_images(const zonetool::iw6::water_t* asset)
		{
			zonetool::iw6::gfx_image::dump(asset->image);
			zonetool::iw6::gfx_image::dump(asset->stagingImage);
		}
	}
}
