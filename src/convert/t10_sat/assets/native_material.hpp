#pragma once

#include "material_splice.hpp"
#include "techset_catalog.hpp"

namespace zonetool::t10::converter::sat::native_shaders
{
	struct donor_techset
	{
		database* owner;
		const target::MaterialTechniqueSet* techset;
		techset_catalog::techset_layout masks;
		buffer_layout layout;
		std::map<std::size_t, lighting_shader> lighting; // technique index
		buffer_slots reserved;
		std::string error;
		bool loaded;
	};

	struct donor_library
	{
		struct zone
		{
			std::shared_ptr<database> db;
			std::unique_ptr<target::loaded_zone> data;
		};

		std::vector<zone> zones;
		std::unordered_map<std::uint64_t, donor_techset> techsets;
	};

	struct native_techset
	{
		std::string name;
		std::uint64_t donor;
		slot_route route;
		std::array<unsigned int, 8> layout;
	};

	struct source_material
	{
		std::array<material_shader, 3> views;
		buffer_slots slots;
	};

	struct lit_shader
	{
		std::size_t view;
		const MaterialShader* shader;
	};

	using shader_programs = std::map<std::uint64_t, std::string>; // donor pixel shader name

	struct native_candidate
	{
		const donor_techset* donor;
		slot_route route;
		std::array<unsigned int, 8> layout;
		std::size_t cost;
		shader_programs programs;
	};

	struct layer_slots
	{
		unsigned int source_first;
		unsigned int source_stride;
		unsigned int first;
		unsigned int stride;
		std::size_t mask; // word of the layer slots in the layout
		bool texture;
	};

	const MaterialTechniqueSet* find_source_techset(const Material& asset);
	bool has_decal_offset(const Material& asset);
	std::string get_decal_techset_name(std::uint64_t donor);
	void dump_decal_techset(const target::MaterialTechniqueSet& techset, database& owner);
	const native_techset* find_native_techset(const Material& asset, const target::Material& converted);
	void finish(std::string& rows, std::string& region_rows);
}
