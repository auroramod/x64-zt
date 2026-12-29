#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "material.hpp"
#include "techset/native.hpp"
#include "water.hpp"

#include "../../iw6_h1/assets/material.hpp"

#include <iw7/assets/techset.hpp>
#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::material
{
	namespace
	{
		namespace target = zonetool::iw7;
		namespace native = techset::native;

		std::set<GfxImage*> native_images;

		void write_json(const std::string& path, const ordered_json& data)
		{
			filesystem::file file(path);
			file.open("wb");
			file.write(data.dump(4));
			file.close();
		}

		std::string clean_name(const std::string& name)
		{
			return utils::string::replace(name, "*", "_");
		}

		std::string_view skip_reference(std::string_view name)
		{
			name.remove_prefix(name.starts_with(','));
			return name;
		}

		unsigned char get_camera_region(const Material* asset)
		{
			switch (asset->cameraRegion)
			{
			case CAMERA_REGION_LIT_OPAQUE:
				return target::CAMERA_REGION_LIT_OPAQUE;
			case CAMERA_REGION_LIT_DECAL:
				return target::CAMERA_REGION_LIT_DECAL;
			case CAMERA_REGION_LIT_TRANS:
				return target::CAMERA_REGION_LIT_TRANS;
			case CAMERA_REGION_EMISSIVE:
			case CAMERA_REGION_DEPTH_HACK:
				return target::CAMERA_REGION_EMISSIVE;
			default:
				return target::CAMERA_REGION_NONE_2;
			}
		}

		unsigned char get_material_type(const Material* asset, const native::native_techset& techset)
		{
			switch (techset.geometry)
			{
			case native::surface_geometry::effect_quad:
				return target::MTL_TYPE_EFFECT_QUAD;
			case native::surface_geometry::effect_mesh:
			case native::surface_geometry::effect_cloud:
				return target::MTL_TYPE_EFFECT_MESH;
			case native::surface_geometry::effect_trail:
				return target::MTL_TYPE_EFFECT_TRAIL;
			default:
				break;
			}

			switch (asset->materialType)
			{
			case MTL_TYPE_WORLD:
				return target::MTL_TYPE_WORLD;
			case MTL_TYPE_WORLD_VERTCOL:
				return target::MTL_TYPE_WORLD_VERTCOL;
			case MTL_TYPE_MODEL_VERTCOL:
			case MTL_TYPE_MODEL_SUBDIV_VERTCOL:
				return target::MTL_TYPE_MODEL_VERTCOL_SELFVIS;
			case MTL_TYPE_MODEL_VERTLIT:
			case MTL_TYPE_MODEL_SUBDIV_VERTLIT:
				return target::MTL_TYPE_MODEL_VERTLIT_SELFVIS;
			case MTL_TYPE_MODEL_VERTLIT_VERTCOL:
			case MTL_TYPE_MODEL_SUBDIV_VERTLIT_VERTCOL:
				return target::MTL_TYPE_MODEL_VERTLIT_VERTCOL_SELFVIS;
			default:
				return target::MTL_TYPE_MODEL_SELFVIS;
			}
		}

		bool has_pass(const native::native_techset& techset, const native::pass_role role)
		{
			return std::ranges::contains(techset.passes, role, &native::native_pass::role);
		}

		unsigned int get_cull_flags(const Material* asset)
		{
			switch (native::get_shaded_state(asset)->loadBits[0] & GFXS0_CULL_MASK)
			{
			case GFXS0_CULL_BACK:
				return target::STATE_FLAG_CULL_BACK;
			case GFXS0_CULL_FRONT:
				return target::STATE_FLAG_CULL_FRONT;
			default:
				return 0;
			}
		}

		unsigned char get_state_flags(const Material* asset, const native::native_techset& techset, const unsigned char region)
		{
			auto flags = target::STATE_FLAG_USES_DEPTH_BUFFER | get_cull_flags(asset);
			flags |= asset->stateFlags & STATE_FLAG_WRITES_DEPTH ? target::STATE_FLAG_WRITES_DEPTH : 0;
			flags |= region == target::CAMERA_REGION_LIT_DECAL ? target::STATE_FLAG_DECAL : 0;
			flags |= has_pass(techset, native::pass_role::lit) ? target::STATE_FLAG_USES_STENCIL_BUFFER : 0;
			return static_cast<unsigned char>(flags);
		}

		unsigned char get_game_flags(const Material* asset)
		{
			const auto flags = asset->info.gameFlags & ~target::MTL_GAMEFLAG_CASTS_SHADOW_MASK;
			return static_cast<unsigned char>(flags | (asset->info.gameFlags & target::MTL_GAMEFLAG_CASTS_SHADOW_MASK ? target::MTL_GAMEFLAG_CASTS_SHADOW : 0));
		}

		unsigned char get_emissive_sort_key(const std::uint32_t key)
		{
			switch (key)
			{
			case 43: // distortion
				return 36;
			case 47: // clouds
				return 30;
			case 48:
			case 53: // view model
				return 35;
			case 49:
				return 36;
			case 50:
				return 37;
			case 51:
				return 38;
			case 52:
				return 39;
			default:
				return key < 47 ? 29 : 40;
			}
		}

		unsigned char get_sort_key(const Material* asset, const native::native_techset& techset, const unsigned char region)
		{
			if (region == target::CAMERA_REGION_EMISSIVE)
			{
				return get_emissive_sort_key(asset->info.sortKey);
			}

			if (has_pass(techset, native::pass_role::sky))
			{
				return 3;
			}

			return static_cast<unsigned char>(region == target::CAMERA_REGION_LIT_OPAQUE || region == target::CAMERA_REGION_NONE_2 ? 2 : asset->info.sortKey + 1);
		}

		ordered_json make_state_json(const native::state_definition& state)
		{
			return
			{
				{"loadBits", state.load_bits},
				{"depthStencilStateBits", state.depth_stencil_bits},
				{"blendStateBits", state.blend_bits},
				{"rasterizerState", state.rasterizer_state},
			};
		}

		void dump_state_files(const std::string& techset, const std::string& name, const std::array<unsigned char, target::TECHNIQUE_COUNT>& entries,
			const ordered_json& states, const unsigned int state_flags)
		{
			target::techset::dump_statebits(techset, name, const_cast<unsigned char*>(entries.data()));
			write_json(std::format("techsets\\state\\{}\\{}.statebitsmap", techset, name), states);
			write_json(std::format("techsets\\state\\{}\\{}.stateinfo", techset, name), {{"stateFlags", state_flags}});
		}

		void dump_states(const Material* asset, const std::string& name, const native::native_techset& techset, const unsigned char state_flags)
		{
			std::array<unsigned char, target::TECHNIQUE_COUNT> entries;
			entries.fill(0xFF);
			for (const auto& [slot, pass] : techset.slots)
			{
				entries[slot] = static_cast<unsigned char>(pass);
			}

			auto state_map = ordered_json::array();
			for (const auto& pass : techset.passes)
			{
				state_map.push_back(make_state_json(native::make_state(asset, techset, pass)));
			}

			dump_state_files(techset.name, name, entries, state_map, state_flags);
		}

		bool is_sun_disc(const Material* asset)
		{
			auto is_disc = false;
			db_enum_assets(ASSET_TYPE_GFXWORLD, [&](void* header)
			{
				const auto* disc = static_cast<GfxWorld*>(header)->sun.spriteMaterial;
				is_disc |= disc && skip_reference(disc->name) == asset->name;
			});
			return is_disc;
		}

		bool uses_2d_techset(const std::string_view techset)
		{
			return techset == "2d" || techset.starts_with("tools_b0c0");
		}

		void dump_2d_states(const Material* asset)
		{
			const auto is_tested = is_sun_disc(asset);
			const auto state = native::make_2d_state(asset, is_tested);
			if (!state)
			{
				return;
			}

			std::array<unsigned char, target::TECHNIQUE_COUNT> entries;
			entries.fill(0xFF);
			for (const auto slot : {target::TECHNIQUE_UNLIT, target::TECHNIQUE_UNLIT_UNK, target::TECHNIQUE_EMISSIVE, target::TECHNIQUE_EMISSIVE_DEBUG})
			{
				entries[slot] = 0;
			}

			const auto flags = target::STATE_FLAG_UNK_2D_ONLY | get_cull_flags(asset) | (is_tested ? target::STATE_FLAG_USES_DEPTH_BUFFER : 0);
			const auto name = clean_name(asset->name);
			dump_state_files("2d", name, entries, ordered_json::array({make_state_json(*state)}), flags);

			std::array<unsigned char, target::TECHNIQUE_COUNT> buffers;
			buffers.fill(0xFF);
			target::techset::dump_constant_buffer_indexes("2d", name, buffers.data());
			target::techset::dump_constant_buffer_def_array("2d", name, 0, nullptr);
		}

		void dump_constant_buffers(const Material* asset, const std::string& name, const native::native_techset& techset)
		{
			std::vector<target::MaterialConstantBufferDef> definitions;
			std::vector<unsigned char> indexes(techset.passes.size(), 0xFF);
			for (auto i = 0u; i < techset.passes.size(); i++)
			{
				const auto& pass = techset.passes[i];
				const auto index = asset->constantBufferIndex[pass.source_type];
				if (index >= asset->constantBufferCount)
				{
					continue;
				}

				const auto& source = asset->constantBufferTable[index];
				target::MaterialConstantBufferDef buffer{};
				buffer.vsDataSize = source.vsDataSize;
				buffer.vsData = source.vsData;
				buffer.vsOffsetDataSize = source.vsOffsetDataSize;
				buffer.vsOffsetData = source.vsOffsetData;
				if (pass.pixel)
				{
					buffer.psDataSize = source.psDataSize;
					buffer.psData = source.psData;
					buffer.psOffsetDataSize = source.psOffsetDataSize;
					buffer.psOffsetData = source.psOffsetData;
				}

				if (buffer.vsDataSize || buffer.psDataSize)
				{
					indexes[i] = static_cast<unsigned char>(definitions.size());
					definitions.emplace_back(buffer);
				}
			}

			std::array<unsigned char, target::TECHNIQUE_COUNT> table;
			table.fill(0xFF);
			for (const auto& [slot, pass] : techset.slots)
			{
				table[slot] = indexes[pass];
			}

			target::techset::dump_constant_buffer_indexes(techset.name, name, table.data());
			target::techset::dump_constant_buffer_def_array(techset.name, name, static_cast<unsigned char>(definitions.size()), definitions.data());
		}

		ordered_json make_textures(const Material* asset)
		{
			auto textures = ordered_json::array();
			for (auto i = 0; i < asset->textureCount; i++)
			{
				const auto& texture = asset->textureTable[i];
				const auto is_water = texture.semantic == TS_WATER_MAP;
				auto* image = is_water ? texture.u.water->image : texture.u.image;
				if (!image)
				{
					throw std::runtime_error("material has a texture without an image");
				}

				if (is_water)
				{
					water::dump(texture.u.water);
				}
				else if (auto* loaded = static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, image->name)))
				{
					native_images.emplace(loaded);
				}

				textures.push_back(
				{
					{"image", image->name},
					{"semantic", is_water ? target::TS_FUNCTION : gfximage::convert_semantic(texture.semantic)},
					{"samplerState", texture.samplerState},
					{"lastCharacter", texture.nameEnd},
					{"firstCharacter", texture.nameStart},
					{"typeHash", texture.nameHash},
				});
			}

			return textures;
		}

		ordered_json make_constants(const Material* asset)
		{
			auto constants = ordered_json::array();
			for (auto i = 0; i < asset->constantCount; i++)
			{
				const auto& constant = asset->constantTable[i];
				constants.push_back(
				{
					{"name", std::string(constant.name, strnlen(constant.name, sizeof(constant.name)))},
					{"nameHash", constant.nameHash},
					{"literal", constant.literal},
				});
			}

			return constants;
		}

		bool is_unlit_emissive(const native::native_techset& techset, const unsigned char region)
		{
			return region == target::CAMERA_REGION_EMISSIVE && has_pass(techset, native::pass_role::unlit)
				&& !std::ranges::any_of(techset.passes, native::is_distortion, &native::native_pass::source);
		}

		void dump_material(Material* asset, const native::native_techset& techset, const std::string& output_name)
		{
			utils::memory::allocator allocator;
			const auto name = clean_name(output_name);
			const auto region = get_camera_region(asset);
			const auto state_flags = get_state_flags(asset, techset, region);

			ordered_json data;
			data["techniqueSet->name"] = techset.name;
			data["gameFlags"] = get_game_flags(asset);
			data["unkFlags"] = 0;
			data["sortKey"] = get_sort_key(asset, techset, region);
			data["renderFlags"] = is_unlit_emissive(techset, region) ? 1 : 0;
			data["textureAtlasRowCount"] = asset->info.textureAtlasRowCount;
			data["textureAtlasColumnCount"] = asset->info.textureAtlasColumnCount;
			data["textureAtlasFrameBlend"] = asset->info.textureAtlasFrameBlend;
			data["textureAtlasAsArray"] = asset->info.textureAtlasAsArray;
			data["surfaceTypeBits"] = static_cast<std::uint64_t>(zonetool::iw6::converter::h1::material::convert(asset, allocator)->info.surfaceTypeBits);
			data["stateFlags"] = state_flags;
			data["cameraRegion"] = region;
			data["materialType"] = get_material_type(asset, techset);
			data["assetFlags"] = 0;
			data["constantTable"] = make_constants(asset);
			data["textureTable"] = make_textures(asset);
			dump_states(asset, name, techset, state_flags);
			dump_constant_buffers(asset, name, techset);
			write_json(std::format("materials\\{}.json", name), data);
		}

		Material* find_material(const char* name)
		{
			return static_cast<Material*>(db_find_asset(ASSET_TYPE_MATERIAL, name));
		}
	}

	bool dump(const char* name)
	{
		static std::unordered_map<std::string, bool> dumped;
		const auto [entry, inserted] = dumped.try_emplace(name);
		if (!inserted)
		{
			return entry->second;
		}

		auto* asset = find_material(name);
		const auto* techset = asset ? native::convert(asset) : nullptr;
		if (techset)
		{
			dump_material(asset, *techset, asset->name);
			entry->second = true;
		}
		else if (asset && asset->techniqueSet && uses_2d_techset(skip_reference(asset->techniqueSet->name)))
		{
			dump_2d_states(asset);
		}

		return entry->second;
	}

	bool dump_effect(const char* name, const zonetool::h1::converter::iw7::material::effect_use& use, const char* output_name)
	{
		using zonetool::h1::converter::iw7::material::effect_geometry;
		static const std::map<effect_geometry, native::surface_geometry> geometries =
		{
			{effect_geometry::quad, native::surface_geometry::effect_quad},
			{effect_geometry::mesh, native::surface_geometry::effect_mesh},
			{effect_geometry::trail, native::surface_geometry::effect_trail},
			{effect_geometry::cloud, native::surface_geometry::effect_cloud},
		};

		auto* asset = find_material(name);
		const auto* techset = asset ? native::convert(asset, geometries.at(use.geometry), use.lit) : nullptr;
		if (techset)
		{
			dump_material(asset, *techset, output_name);
		}

		return techset;
	}

	bool is_effect(const Material* asset)
	{
		if (!asset->techniqueSet || asset->materialType != MTL_TYPE_DEFAULT)
		{
			return false;
		}

		const auto techset = skip_reference(asset->techniqueSet->name);
		return techset.starts_with("effect_") || techset.starts_with("distortion_") || techset.starts_with("particle_cloud_");
	}

	bool keeps_vertex_layers(const char* name)
	{
		const auto* asset = find_material(name);
		return asset && native::convert(asset);
	}

	bool reads_vertex_light(const char* name)
	{
		const auto* asset = find_material(name);
		const auto* techset = asset ? native::convert(asset) : nullptr;
		return techset && techset->geometry == native::surface_geometry::vertex_lit_model;
	}

	void finish()
	{
		for (auto* image : native_images)
		{
			gfximage::dump(image);
		}

		native_images.clear();
	}
}
