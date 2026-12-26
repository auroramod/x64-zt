#pragma once

#include <formats/dxil_slice.hpp>

namespace zonetool::iw8::converter::iw9::material
{
	struct material_roles
	{
		std::string normal_x;
		std::string normal_y;
		std::string metal;
		std::string metal_scale;
		std::string red;
		std::string green;
		std::string blue;
		std::string gloss;
		std::string occlusion;
		std::string luminance;

		std::array<const std::string*, 9> values() const;
	};

	struct material_slot
	{
		unsigned char target;
		unsigned short source;

		auto operator<=>(const material_slot&) const = default;
	};

	struct material_reader
	{
		const dxil::function_text& function;
		std::optional<std::size_t> decal_loop;
		std::vector<std::pair<std::string, std::string>> loop_values;

		std::string resolve(const std::string& value) const;
		dxil::value_set slice(const std::vector<std::string>& roots) const;
	};

	struct material_shader : dxil::code_slice
	{
		std::unique_ptr<dxil::function_text> function;
		material_roles roles;
		dxil::value_map aliases;
		std::unordered_map<std::string, std::string> handles;
		std::map<unsigned short, unsigned short> texture_ids; // register, material texture
		std::map<unsigned short, unsigned short> constant_ids; // cb3 row, material constant
		std::vector<material_slot> textures;
		std::vector<material_slot> constants;
		std::set<unsigned short> dropped_constants;
		bool srgb_vertex_color;
	};

	struct lighting_shader
	{
		std::unique_ptr<dxil::function_text> function;
		std::unordered_map<std::string, std::string material_roles::*> roles;
		std::unordered_map<int, std::string> samplers;
		std::string material_buffer;
		std::string material_offset;
		std::string coverage;
		dxil::value_map unoccluded; // value, value without material occlusion
		dxil::value_set ambient_diffuse;
		int texture_range;
		int sampler_range;
		std::size_t block;
		std::size_t position;
	};

	material_shader read_material_shader(const MaterialTechnique* technique);
	lighting_shader read_lighting_shader(std::string_view container);
	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, std::size_t donor_flags_row);
}
