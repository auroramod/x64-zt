#include <std_include.hpp>

#include "../include.hpp"
#include "material.hpp"
#include "gfx_image.hpp"
#include "techset.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace material
	{
		namespace
		{
			unsigned char convert_sort_key(const zonetool::iw4::Material* asset)
			{
				const auto techset = asset->techniqueSet.get();
				const auto is_2d = asset->cameraRegion == zonetool::iw4::CAMERA_REGION_NONE && techset && std::string_view(techset->name.get()).starts_with("2d");
				return is_2d && asset->sortKey == 47 ? 54 : asset->sortKey;
			}

			zonetool::iw5::GfxImage* image_reference(const zonetool::iw4::GfxImage* image, x86::allocator& allocator)
			{
				if (!image)
				{
					return nullptr;
				}

				const auto reference = allocator.allocate<zonetool::iw5::GfxImage>();
				reference->name.value = image->name.value;
				return reference;
			}

			void copy_state_bits(const zonetool::iw4::Material* asset, zonetool::iw5::Material* new_asset, x86::allocator& allocator)
			{
				techset::convert_state_bits_entry(reinterpret_cast<const unsigned char*>(asset->stateBitsEntry), new_asset->stateBitsEntry);
				new_asset->stateBitsCount = asset->stateBitsCount;

				if (const auto source = asset->stateBitsTable.get(); source && asset->stateBitsCount > 0)
				{
					static_assert(sizeof(zonetool::iw5::GfxStateBits) == sizeof(zonetool::iw4::GfxStateBits));
					const auto bits = allocator.allocate<zonetool::iw5::GfxStateBits>(asset->stateBitsCount);
					std::memcpy(bits, source, sizeof(zonetool::iw5::GfxStateBits) * asset->stateBitsCount);
					new_asset->stateBitsTable = bits;
				}
			}
		}

		zonetool::iw5::Material* convert(zonetool::iw4::Material* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::Material>();

			new_asset->info.name.value = asset->name.value;
			new_asset->info.gameFlags = asset->gameFlags;
			new_asset->info.sortKey = convert_sort_key(asset);
			new_asset->info.textureAtlasRowCount = asset->textureAtlasRowCount;
			new_asset->info.textureAtlasColumnCount = asset->textureAtlasColumnCount;
			new_asset->info.surfaceTypeBits = asset->surfaceTypeBits;

			copy_state_bits(asset, new_asset, allocator);

			new_asset->textureCount = asset->textureCount;
			new_asset->constantCount = asset->constantCount;
			new_asset->stateFlags = asset->stateFlags;
			new_asset->cameraRegion = asset->cameraRegion;

			if (const auto techset = asset->techniqueSet.get())
			{
				new_asset->techniqueSet = techset::convert(techset, allocator);
			}

			if (const auto source = asset->textureTable.get())
			{
				const auto textures = allocator.allocate<zonetool::iw5::MaterialTextureDef>(asset->textureCount);
				for (auto i = 0; i < asset->textureCount; i++)
				{
					std::memcpy(&textures[i], &source[i], offsetof(zonetool::iw5::MaterialTextureDef, u));

					if (source[i].semantic == 11) // water
					{
						const auto water = allocator.allocate<zonetool::iw5::water_t>();
						static_assert(sizeof(zonetool::iw5::water_t) == sizeof(zonetool::iw4::water_t));
						std::memcpy(water, source[i].u.water.get(), sizeof(*water));
						water->image = image_reference(source[i].u.water.get()->image.get(), allocator);
						textures[i].u.water = water;
					}
					else
					{
						const auto image = source[i].u.image.get();
						textures[i].u.image = image ? gfx_image::convert(image) : nullptr;
					}
				}
				new_asset->textureTable = textures;
			}

			if (const auto source = asset->constantTable.get())
			{
				static_assert(sizeof(zonetool::iw5::MaterialConstantDef) == sizeof(zonetool::iw4::MaterialConstantDef));
				const auto constants = allocator.allocate<zonetool::iw5::MaterialConstantDef>(asset->constantCount);
				std::memcpy(constants, source, sizeof(zonetool::iw5::MaterialConstantDef) * asset->constantCount);
				new_asset->constantTable = constants;
			}

			return new_asset;
		}

		zonetool::iw5::Material* convert_surface(zonetool::iw4::Material* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::Material>();
			new_asset->info.name.value = asset->name.value;
			new_asset->info.sortKey = convert_sort_key(asset);
			new_asset->stateFlags = asset->stateFlags;
			new_asset->cameraRegion = asset->cameraRegion;
			copy_state_bits(asset, new_asset, allocator);
			return new_asset;
		}

		void set_depth_test(zonetool::iw5::Material* asset)
		{
			for (auto i = 0; i < asset->stateBitsCount; i++)
			{
				asset->stateBitsTable[i].loadBits[1] = zonetool::iw5::GFXS1_DEPTHTEST_LESSEQUAL;
			}
		}
	}
}
