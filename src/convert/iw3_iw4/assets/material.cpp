#include <std_include.hpp>

#include "../include.hpp"
#include "material.hpp"
#include "gfx_image.hpp"
#include "techset.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace material
	{
		namespace
		{
			const std::unordered_map<unsigned char, unsigned char> sort_keys =
			{
				{0, 43},
				{3, 0},
				{4, 1},
				{5, 2},
				{6, 3},
				{7, 4},
				{8, 5},
				{9, 6},
				{10, 7},
				{11, 8},
				{12, 9},
				{13, 10},
				{14, 11},
				{15, 12},
				{24, 13},
				{29, 14},
				{30, 15},
				{31, 16},
				{32, 17},
				{33, 17}, // guess
				{34, 4}, // hair, matched to a german shepherd material
				{35, 19},
				{36, 20},
				{37, 33}, // guess
				{38, 24},
				{39, 25},
				{40, 44}, // guess
				{41, 45}, // guess
				{42, 46}, // guess
				{43, 29},
				{48, 48},
				{51, 9},
				{56, 49},
				{57, 50},
				{58, 51},
				{59, 53},
			};

			const std::unordered_map<unsigned char, unsigned char> emissive_sort_keys =
			{
				{24, 48},
				{43, 47},
			};

			const std::unordered_map<unsigned char, unsigned char> none_sort_keys =
			{
				{4, 34},
				{12, 34},
				{43, 47},
			};

			unsigned char convert_sort_key(const zonetool::iw3::Material* asset)
			{
				const auto source = asset->info.sortKey;
				if (asset->cameraRegion == zonetool::iw3::CAMERA_REGION_EMISSIVE && emissive_sort_keys.contains(source))
				{
					return emissive_sort_keys.at(source);
				}

				if (asset->cameraRegion == zonetool::iw3::CAMERA_REGION_NONE && none_sort_keys.contains(source))
				{
					return none_sort_keys.at(source);
				}

				if (sort_keys.contains(source))
				{
					return sort_keys.at(source);
				}

				ZONETOOL_ERROR("sort key %d of material %s has no iw4 counterpart", source, asset->info.name.get());
				return source;
			}

			bool has_alpha_tested_shadow(const zonetool::iw3::Material* asset)
			{
				const auto entry = static_cast<unsigned char>(asset->stateBitsEntry[zonetool::iw3::TECHNIQUE_BUILD_SHADOWMAP_DEPTH]);
				if (entry >= asset->stateBitsCount)
				{
					return false;
				}

				return !(asset->stateBitsTable[entry].loadBits.raw[0] & zonetool::iw3::GFXS0_ATEST_DISABLE);
			}

			unsigned char convert_game_flags(const zonetool::iw3::Material* asset)
			{
				const auto source = asset->info.gameFlags;
				if (!(source & zonetool::iw3::MTL_GAMEFLAG_CASTS_SHADOW) || !has_alpha_tested_shadow(asset))
				{
					return source;
				}

				return (source & ~zonetool::iw3::MTL_GAMEFLAG_CASTS_SHADOW) | zonetool::iw4::MTL_GAMEFLAG_CASTS_SHADOW_ATEST;
			}

			zonetool::iw4::GfxImage* image_reference(const zonetool::iw3::GfxImage* image, x86::allocator& allocator)
			{
				if (!image)
				{
					return nullptr;
				}

				const auto reference = allocator.allocate<zonetool::iw4::GfxImage>();
				reference->name.value = image->name.value;
				return reference;
			}

			void copy_state_bits(const zonetool::iw3::Material* asset, zonetool::iw4::Material* new_asset, x86::allocator& allocator)
			{
				techset::convert_state_bits_entry(reinterpret_cast<const unsigned char*>(asset->stateBitsEntry), reinterpret_cast<unsigned char*>(new_asset->stateBitsEntry));
				new_asset->stateBitsCount = asset->stateBitsCount;

				if (const auto source = asset->stateBitsTable.get(); source && asset->stateBitsCount > 0)
				{
					const auto bits = allocator.allocate<zonetool::iw4::GfxStateBits>(asset->stateBitsCount);
					for (auto i = 0; i < asset->stateBitsCount; i++)
					{
						bits[i].loadBits[0] = source[i].loadBits.raw[0];
						bits[i].loadBits[1] = source[i].loadBits.raw[1];
					}
					new_asset->stateBitsTable = bits;
				}
			}
		}

		zonetool::iw4::Material* convert(zonetool::iw3::Material* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::Material>();

			new_asset->name.value = asset->info.name.value;
			new_asset->gameFlags = convert_game_flags(asset);
			new_asset->sortKey = convert_sort_key(asset);
			new_asset->textureAtlasRowCount = asset->info.textureAtlasRowCount;
			new_asset->textureAtlasColumnCount = asset->info.textureAtlasColumnCount;
			new_asset->surfaceTypeBits = asset->info.surfaceTypeBits;
			new_asset->hashIndex = asset->info.hashIndex;

			copy_state_bits(asset, new_asset, allocator);

			new_asset->textureCount = asset->textureCount;
			new_asset->constantCount = asset->constantCount;
			new_asset->stateFlags = asset->stateFlags;
			new_asset->cameraRegion = asset->cameraRegion >= zonetool::iw3::CAMERA_REGION_NONE
				? static_cast<char>(zonetool::iw4::CAMERA_REGION_NONE)
				: static_cast<char>(asset->cameraRegion);

			if (const auto techset = asset->techniqueSet.get())
			{
				new_asset->techniqueSet = techset::convert(techset, allocator);
			}

			if (const auto source = asset->textureTable.get())
			{
				const auto textures = allocator.allocate<zonetool::iw4::MaterialTextureDef>(asset->textureCount);
				static_assert(sizeof(zonetool::iw4::MaterialTextureDef) == sizeof(zonetool::iw3::MaterialTextureDef));
				for (auto i = 0; i < asset->textureCount; i++)
				{
					std::memcpy(&textures[i], &source[i], sizeof(textures[i]));

					if (source[i].semantic == 11) // water
					{
						const auto water = allocator.allocate<zonetool::iw4::water_t>();
						static_assert(sizeof(zonetool::iw4::water_t) == sizeof(zonetool::iw3::water_t));
						std::memcpy(water, source[i].u.water.get(), sizeof(*water));
						water->image = image_reference(source[i].u.water.get()->image.get(), allocator);
						textures[i].u.water = water;
					}
					else
					{
						const auto image = source[i].u.image.get();
						textures[i].u.image = image ? gfx_image::convert(image, allocator) : nullptr;
					}
				}
				new_asset->textureTable = textures;
			}

			if (const auto source = asset->constantTable.get())
			{
				static_assert(sizeof(zonetool::iw4::MaterialConstantDef) == sizeof(zonetool::iw3::MaterialConstantDef));
				const auto constants = allocator.allocate<zonetool::iw4::MaterialConstantDef>(asset->constantCount);
				std::memcpy(constants, source, sizeof(zonetool::iw4::MaterialConstantDef) * asset->constantCount);
				new_asset->constantTable = constants;
			}

			return new_asset;
		}

		zonetool::iw4::Material* convert_surface(zonetool::iw3::Material* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::Material>();
			new_asset->name.value = asset->info.name.value;
			new_asset->sortKey = convert_sort_key(asset);
			new_asset->stateFlags = asset->stateFlags;
			new_asset->cameraRegion = asset->cameraRegion >= zonetool::iw3::CAMERA_REGION_NONE
				? static_cast<char>(zonetool::iw4::CAMERA_REGION_NONE)
				: static_cast<char>(asset->cameraRegion);
			copy_state_bits(asset, new_asset, allocator);
			return new_asset;
		}
	}
}
