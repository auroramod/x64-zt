#pragma once

#include "material_splice.hpp"
#include <io/game_files.hpp>

namespace zonetool::iw9::converter::jup::material
{
	using constant_value = std::array<float, 4>;

	struct donor_material
	{
		std::map<unsigned char, std::uint64_t> textures;
		std::map<unsigned char, constant_value> constants;
		std::array<std::uint32_t, 2> unknown28;
	};

	using donor_materials = std::unordered_map<std::uint64_t, donor_material>;

	struct native_material
	{
		std::uint64_t techset;
		slot_route route;
		const donor_material* donor;
	};

	struct donor_techset
	{
		const zonetool::jup::MaterialTechniqueSet* techset;
		const donor_material* material;
		buffer_layout layout;
		material_slots other_slots;
		std::map<std::size_t, lighting_shader> lighting;
		std::string error;
		bool loaded;
	};

	struct donor_zone
	{
		std::shared_ptr<database> assets;
		std::unique_ptr<zonetool::jup::loaded_zone> zone;
	};

	struct donor_library
	{
		std::unique_ptr<game_files::source> jup_files;
		std::vector<donor_zone> zones;
		std::deque<donor_techset> techsets;
	};

	const native_material* find_native_material(const Material* asset, const donor_materials& donors, const std::vector<std::string>& techset_zones);
	std::optional<std::uint64_t> find_additive_techset(const Material* asset, std::uint64_t donor_techset);
	void finish_native_materials();
	bool has_decal_offset(const MaterialTechniqueSet* techset);
	zonetool::jup::MaterialTechniqueSet* make_decal_techset(const zonetool::jup::MaterialTechniqueSet* donor, const std::string& name, utils::memory::allocator& allocator);
}
