#pragma once

#include "material_splice.hpp"
#include <io/game_files.hpp>

namespace zonetool::jup::converter::t10::material
{
	using donor_material_list = std::vector<const zonetool::t10::Material*>;

	struct native_techset
	{
		std::uint64_t name;
		std::uint64_t donor;
		slot_route route;
		material_slots reserved;
		unsigned int layer_count;
	};

	struct donor_techset
	{
		database* owner;
		const zonetool::t10::MaterialTechniqueSet* techset;
		buffer_layout layout;
		material_slots reserved;
		material_slots kept; // without the replaced shaders
		std::map<std::size_t, lighting_shader> lighting;
		std::string error;
		bool loaded;
	};

	struct donor_library
	{
		std::unique_ptr<game_files::source> t10_files;
		std::vector<t10_zone> zones;
		std::unordered_map<std::uint64_t, donor_techset> techsets;
	};

	bool has_native_shaders(const Material* asset);
	bool has_decal_offset(const Material* asset);
	std::string get_decal_techset_name(std::uint64_t donor);
	std::string dump_decal_techset(const zonetool::t10::MaterialTechniqueSet* techset, database& owner);
	const native_techset* find_native_techset(const Material* asset, std::uint32_t material_flags, const std::function<donor_material_list()>& get_donors);
	std::string finish_native_techsets();
}
