#include <std_include.hpp>
#include "../include.hpp"
#include "material.hpp"
#include "gfximage.hpp"
#include "techset.hpp"

#include <list>

namespace zonetool::iw8::converter::backport::material
{
	namespace
	{
		constexpr auto ocean_water_techset = "twc/lit_3_lit_bad_ta1_804006_1002000000010000_0_1_1_0_0_13810015b_0_0_1_0_0";
		constexpr auto ocean_inches_per_uv = 330571.0f;

		bool has_texture_index(const Material* asset, const unsigned char index)
		{
			for (auto i = 0; asset->textureTable && i < asset->textureCount; ++i)
			{
				if (asset->textureTable[i].index == index)
				{
					return true;
				}
			}
			return false;
		}

		const char* default_image_for_slot(const std::uint16_t index)
		{
			if (index == MATERIAL_TEXTURE_LAYER_NORMAL)
			{
				return "$identitynormalmap";
			}
			if (index == MATERIAL_TEXTURE_LAYER_MASK || index == MATERIAL_TEXTURE_LAYER_ALPHA || index == 145)
			{
				return "$white";
			}
			return "$black";
		}

		void set_constant(std::vector<MaterialConstantDef>& constants, const unsigned char index, const std::array<float, 4>& literal)
		{
			for (auto& c : constants)
			{
				if (c.index == index)
				{
					std::memcpy(c.literal, literal.data(), sizeof(c.literal));
					return;
				}
			}
			MaterialConstantDef entry{};
			entry.index = index;
			std::memcpy(entry.literal, literal.data(), sizeof(entry.literal));
			constants.emplace_back(entry);
		}

		const MaterialTextureDef* find_texture(const Material* asset, const unsigned char index)
		{
			for (auto i = 0; asset->textureTable && i < asset->textureCount; ++i)
			{
				if (asset->textureTable[i].index == index)
				{
					return &asset->textureTable[i];
				}
			}
			return nullptr;
		}

		const MaterialConstantDef* find_constant(const Material* asset, const unsigned char index)
		{
			for (auto i = 0; asset->constantTable && i < asset->constantCount; ++i)
			{
				if (asset->constantTable[i].index == index)
				{
					return &asset->constantTable[i];
				}
			}
			return nullptr;
		}

		bool try_dump_ocean_atlas(Material* asset)
		{
			if (!is_ocean_atlas(asset))
			{
				return false;
			}

			const auto wave_a_scale = find_constant(asset, 83)->literal[0];
			const auto wave_b_scale = find_constant(asset, 84)->literal[0];

			if (techset::required_textures(ocean_water_techset).empty())
			{
				return false;
			}

			auto converted = *asset;
			converted.materialType = static_cast<MaterialGeometryType>(converted.materialType | MTL_TYPE_VERTCOL);
			auto techset = *asset->techniqueSet;
			techset.name = ocean_water_techset;
			converted.techniqueSet = &techset;

			GfxImage white_img{};
			white_img.name = "$white";
			GfxImage black_img{};
			black_img.name = "$black";

			const auto* color_tex = find_texture(asset, 0);
			const auto* normal_tex = find_texture(asset, 138);
			auto* color_ptr = color_tex && color_tex->image ? color_tex->image : &black_img;
			auto* normal_ptr = normal_tex && normal_tex->image ? normal_tex->image : &black_img;

			std::array<MaterialTextureDef, 4> textures
			{
				MaterialTextureDef{0, color_ptr},
				MaterialTextureDef{9, normal_ptr},
				MaterialTextureDef{27, &white_img},
				MaterialTextureDef{59, &black_img},
			};
			converted.textureCount = static_cast<unsigned char>(textures.size());
			converted.textureTable = textures.data();

			std::vector<MaterialConstantDef> constants;
			for (auto i = 0; asset->constantTable && i < asset->constantCount; ++i)
			{
				const auto idx = asset->constantTable[i].index;
				if (idx == 0 || idx == 9 || idx == 72)
				{
					constants.emplace_back(asset->constantTable[i]);
				}
			}

			MaterialLayerRangesConstant ranges{};
			if (const auto* src_ranges = find_constant(asset, 54))
			{
				std::memcpy(&ranges, src_ranges->literal, sizeof(ranges));
			}
			else
			{
				ranges.unknown0 = 0xC;
				ranges.unknown8[0] = 0x4f800000u;
			}
			ranges.glossScale = 0xC0;
			ranges.glossOffset = 0x30;
			ranges.normalScale = 0xFF;
			std::array<float, 4> water_ranges{};
			std::memcpy(water_ranges.data(), &ranges, sizeof(water_ranges));
			set_constant(constants, 54, water_ranges);
			set_constant(constants, 110, {0.65f, ocean_inches_per_uv * wave_a_scale, 35.0f * wave_a_scale, -35.0f * wave_a_scale});
			set_constant(constants, 111, {0.35f, ocean_inches_per_uv * wave_b_scale, -12.0f * wave_b_scale, -34.0f * wave_b_scale});
			std::ranges::sort(constants, {}, &MaterialConstantDef::index);
			converted.constantCount = static_cast<unsigned char>(constants.size());
			converted.constantTable = constants.data();

			converted.constantBufferCount = 0;
			converted.constantBufferIndex = nullptr;
			converted.constantBufferTable = nullptr;

			add_csv_row("image", ",$white");
			add_csv_row("image", ",$black");

			techset::use(ocean_water_techset, true);
			ZONETOOL_INFO("Material \"%s\": converted 1.67 ocean atlas to IW8 1.20 scrolling water \"%s\"", asset->name, ocean_water_techset);
			zonetool::iw8::material::dump(&converted);
			return true;
		}
	}

	bool is_ocean_atlas(const Material* asset)
	{
		const std::string_view ts_name = asset->techniqueSet && asset->techniqueSet->name ? asset->techniqueSet->name : "";
		if (!ts_name.starts_with("tw/lit_3_lit_bad_ta1_") || !has_texture_index(asset, 138) || !has_texture_index(asset, 140))
		{
			return false;
		}

		const auto* wave_a = find_constant(asset, 83);
		const auto* wave_b = find_constant(asset, 84);
		return wave_a && wave_b && wave_a->literal[0] > 0.0f && wave_b->literal[0] > 0.0f;
	}

	const char* ocean_normal_atlas(const Material* asset)
	{
		if (!is_ocean_atlas(asset))
		{
			return nullptr;
		}

		const auto* tex = find_texture(asset, 138);
		return tex && tex->image ? tex->image->name : nullptr;
	}

	void dump(Material* asset)
	{
		if (!asset->techniqueSet)
		{
			zonetool::iw8::material::dump(asset);
			return;
		}

		if (try_dump_ocean_atlas(asset))
		{
			return;
		}

		const auto mapping = techset::map(asset);
		if (!mapping)
		{
			ZONETOOL_WARNING("Material \"%s\" keeps techset \"%s\", IW8 1.20 has no techset for it", asset->name, asset->techniqueSet->name);
			zonetool::iw8::material::dump(asset);
			return;
		}

		auto converted = *asset;
		auto techset = *asset->techniqueSet;
		techset.name = mapping->name.data();
		converted.techniqueSet = &techset;

		std::vector<MaterialTextureDef> textures;
		if (converted.textureTable && converted.textureCount)
		{
			textures.assign(converted.textureTable, converted.textureTable + converted.textureCount);
		}
		std::list<GfxImage> synth_images;
		auto added_textures = false;
		for (const auto req_idx : techset::required_textures(mapping->name))
		{
			const auto found = std::ranges::any_of(textures, [req_idx](const MaterialTextureDef& def)
			{
				return def.index == req_idx;
			});
			if (!found)
			{
				auto& img = synth_images.emplace_back();
				img.name = default_image_for_slot(req_idx);
				textures.emplace_back(MaterialTextureDef{static_cast<unsigned char>(req_idx), &img});
				add_csv_row("image", ","s + img.name);
				added_textures = true;
				ZONETOOL_INFO("Material \"%s\": added \"%s\" for missing texture slot %u", asset->name, img.name, req_idx);
			}
		}
		if (added_textures)
		{
			std::ranges::sort(textures, {}, &MaterialTextureDef::index);
			converted.textureCount = static_cast<unsigned char>(textures.size());
			converted.textureTable = textures.data();
		}

		const auto closest = mapping->kind == techset::match::closest;
		if (closest)
		{
			ZONETOOL_WARNING("Material \"%s\": techset \"%s\" has no IW8 1.20 build, it uses \"%s\"", asset->name, asset->techniqueSet->name, techset.name); // TODO: closest 1.20 techset, convert natively

			if (converted.constantCount)
			{
				converted.constantBufferCount = 0;
				converted.constantBufferIndex = nullptr;
				converted.constantBufferTable = nullptr;
			}
		}

		techset::use(mapping->name, closest && converted.constantCount);
		zonetool::iw8::material::dump(&converted);
	}

	void dump_pending()
	{
	}
}
