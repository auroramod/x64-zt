#pragma once

#include <formats/shaders/dxil_slice.hpp>

namespace zonetool::iw9::converter::jup::material
{
	enum surface_field : std::uint8_t
	{
		surface_normal_x,
		surface_normal_y,
		surface_red,
		surface_green,
		surface_blue,
		surface_metal,
		surface_gloss,
		surface_occlusion,
		surface_emissive_red,
		surface_emissive_green,
		surface_emissive_blue,
		surface_unknown11,
		surface_unknown12,
		surface_luminance,
		surface_coverage,
		surface_thickness,
		surface_unknown16, // three values
		surface_unknown19 = surface_unknown16 + 3, // three values
		surface_unknown22 = surface_unknown19 + 3, // JUP only
		surface_field_count,
	};

	using surface_values = std::array<std::string, surface_field_count>;
	using slot_set = std::set<unsigned char>;
	using slot_map = std::map<unsigned char, unsigned char>;

	struct buffer_layout
	{
		std::vector<unsigned char> constants;
		std::vector<unsigned char> textures;
	};

	struct material_slots
	{
		slot_set constants;
		slot_set textures;
	};

	struct object_surface
	{
		std::size_t block;
		std::vector<const dxil::instruction*> merge;
		std::vector<std::string> values;
	};

	struct surface_shader
	{
		std::unique_ptr<dxil::function_text> function;
		surface_values surface;
	};

	struct material_shader : surface_shader
	{
		dxil::code_slice code;
		buffer_layout layout;
		material_slots slots;
		std::vector<dxil::signature_element> inputs;
		bool specular_occlusion;
		bool sharpened_probes;
		bool squared_decal_masks;
	};

	struct lighting_shader : surface_shader
	{
		dxil::code_slice prelude;
		std::size_t position;
		dxil::ambient_term ambient;
		std::vector<dxil::probe_gloss> probe_glosses;
		dxil::decal_mask_term decal_masks;
		material_slots slots;
		std::vector<dxil::signature_element> inputs;
	};

	struct slot_route
	{
		slot_map constants;
		slot_map textures;
		buffer_layout layout;
	};

	material_shader read_material_shader(std::string_view container, const buffer_layout& layout);
	lighting_shader read_lighting_shader(std::string_view container, const buffer_layout& layout);
	material_slots read_material_slots(std::string_view container, const buffer_layout& layout);
	slot_route make_slot_route(const material_slots& material, const material_slots& lighting, const material_slots& other, const buffer_layout& layout);
	bool has_same_fields(const material_shader& material, const lighting_shader& lighting);
	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const slot_route& route);
}
