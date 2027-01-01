#include <std_include.hpp>
#include "../include.hpp"
#include "material.hpp"
#include "techset/statebits.hpp"
#include "techset/techset.hpp"
#include "water.hpp"

#include <assets/water_map.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace material
	{
		namespace
		{
			std::uint8_t get_material_type_from_name(const std::string& name)
			{
				auto prefix_idx = name.find("/");
				if (prefix_idx != std::string::npos && prefix_idx)
				{
					std::string prefix = std::string(name.begin(), name.begin() + prefix_idx);
					if (prefix == "m")
					{
						return zonetool::iw6::MTL_TYPE_MODEL;
					}
					else if (prefix == "me")
					{
						return zonetool::iw6::MTL_TYPE_MODEL_VERTCOL;
					}
					else if (prefix == "mc")
					{
						return zonetool::iw6::MTL_TYPE_MODEL_VERTCOL;
					}
					else if (prefix == "w")
					{
						return zonetool::iw6::MTL_TYPE_WORLD;
					}
					else if (prefix == "wc")
					{
						return zonetool::iw6::MTL_TYPE_WORLD_VERTCOL;
					}
					else if (prefix != "gfx")
					{
						ZONETOOL_WARNING("Unknown material type for prefix \"%s\" (material: %s)", prefix.data(), name.data());
					}
				}
				return zonetool::iw6::MTL_TYPE_DEFAULT;
			}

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

		}

		void dump(Material* asset)
		{
			if (asset)
			{
				utils::memory::allocator allocator;
				const auto name = get_target_name<zonetool::iw6::Material>(asset->name.get(), allocator);
				auto c_name = clean_name(name);

				ordered_json matdata;

				matdata["name"] = name;

				if (asset->techniqueSet)
				{
					try
					{
						matdata["techniqueSet->name"] = techset::dump(asset, c_name);
						matdata["techniqueSet->og_name"] = asset->techniqueSet->name.get();
					}
					catch (const std::exception& error)
					{
						ZONETOOL_ERROR("Could not convert techset \"%s\" of material \"%s\": %s", asset->techniqueSet->name.get(), asset->name.get(), error.what());
						return;
					}
				}

				matdata["gameFlags"] = asset->info.gameFlags; // convert
				matdata["sortKey"] = asset->info.sortKey;
				matdata["renderFlags"] = 0; // idk

				matdata["textureAtlasRowCount"] = asset->info.textureAtlasRowCount;
				matdata["textureAtlasColumnCount"] = asset->info.textureAtlasColumnCount;
				matdata["textureAtlasFrameBlend"] = 0;
				matdata["textureAtlasAsArray"] = 0;

				matdata["surfaceTypeBits"] = asset->info.surfaceTypeBits; // convert
				// hashIndex;

				matdata["stateFlags"] = techset::convert_state_flags(asset);
				matdata["cameraRegion"] = techset::convert_camera_region(asset);
				matdata["materialType"] = get_material_type_from_name(asset->name.get());
				matdata["assetFlags"] = zonetool::iw6::MTL_ASSETFLAG_NONE;

				ordered_json constant_table = json::array();
				for (auto i = 0; i < asset->constantCount; i++)
				{
					const auto& constant = asset->constantTable[i];

					ordered_json table;
					table["name"] = std::string(constant.name, strnlen(constant.name, sizeof(constant.name)));
					table["nameHash"] = constant.nameHash;
					table["literal"] = constant.literal;
					constant_table.push_back(table);
				}

				matdata["constantTable"] = constant_table;

				ordered_json material_images = json::array();
				for (auto i = 0; i < asset->textureCount; i++)
				{
					ordered_json image;
					if (asset->textureTable[i].semantic == TS_WATER_MAP)
					{
						const auto water = water::convert(asset->textureTable[i].u.water.get(), allocator);
						image["image"] = water->image->name;
						image["waterinfo"] = water_map::dump(water);
						water::dump_images(water);
					}
					else
					{
						if (asset->textureTable[i].u.image && asset->textureTable[i].u.image->name.get())
						{
							image["image"] = get_target_name<zonetool::iw6::GfxImage>(asset->textureTable[i].u.image->name.get(), allocator);
						}
						else
						{
							image["image"] = "";
						}
					}

					image["semantic"] = asset->textureTable[i].semantic; // convert? ( should be the same )
					image["samplerState"] = asset->textureTable[i].samplerState == 11 ? 19 : asset->textureTable[i].samplerState; // convert? ( should be fine )
					image["lastCharacter"] = asset->textureTable[i].nameEnd;
					image["firstCharacter"] = asset->textureTable[i].nameStart;
					image["typeHash"] = asset->textureTable[i].nameHash;
					material_images.push_back(image);
				}

				matdata["textureTable"] = material_images;

				auto file = zonetool::filesystem::file("materials\\"s + c_name + ".json"s);
				file.open("wb");
				file.write(matdata.dump(4, ' ', true, nlohmann::detail::error_handler_t::replace));
				file.close();
			}
		}
	}
}
