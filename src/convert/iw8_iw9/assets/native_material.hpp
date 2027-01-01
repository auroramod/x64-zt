#pragma once

#include "material.hpp"
#include "material_splice.hpp"

#include <iw9/zone/loader.hpp>

namespace zonetool::iw8::converter::iw9::material
{
	struct native_query
	{
		unsigned int material_type;
		unsigned char camera_region;
		bool two_sided;
		bool decal;
		int layer_count;
	};

	struct native_material
	{
		stock_material stock;
		std::vector<material_slot> textures;
		std::vector<material_slot> constants;
		zonetool::iw9::MaterialConstantDef lighting_flags;
	};

	struct native_donor
	{
		const stock_material* stock;
		const zonetool::iw9::MaterialTechniqueSet* techset;
		std::size_t lighting_flags_row;
	};

	struct lighting_entry
	{
		std::optional<lighting_shader> shader;
		std::string error;
	};

	struct donor_library
	{
		std::shared_ptr<database> assets;
		std::unique_ptr<zonetool::iw9::loaded_zone> zone;
		std::unordered_map<std::uint64_t, const zonetool::iw9::MaterialTechniqueSet*> techsets;
		std::unordered_map<const zonetool::iw9::MaterialPixelShader*, lighting_entry> lighting;
		std::unordered_set<std::string> used_shaders;
	};

	using shader_dumper = std::function<void(const zonetool::iw9::loaded_zone&, const std::unordered_set<std::string>&)>;

	const native_material* find_native_material(const Material* asset, const native_query& query, const std::vector<stock_material>& stock_materials, const char* techset_zone);
	void finish_native_materials(const shader_dumper& dump_shaders);
	void set_slot_masks(zonetool::iw9::Material* material);
}
