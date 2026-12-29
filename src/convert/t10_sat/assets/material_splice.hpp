#pragma once

#include <formats/shaders/dxil_slice.hpp>

#include "../include.hpp"

namespace zonetool::t10::converter::sat::native_shaders
{
	enum surface_field : std::uint8_t
	{
		surface_normal_x,
		surface_normal_y,
		surface_red,
		surface_emissive_red = surface_red + 3,
		surface_sheen_red = surface_emissive_red + 3,
		surface_subsurface_red = surface_sheen_red + 3,
		surface_absorption_red = surface_subsurface_red + 3,
		surface_unknown17 = surface_absorption_red + 3, // three values
		surface_metal = surface_unknown17 + 3,
		surface_coverage,
		surface_gloss,
		surface_occlusion,
		surface_subsurface_distance,
		surface_thickness,
		surface_sheen_exponent, // SAT: (5 - exponent) / 4
		surface_sheen_scale, // SAT only
		surface_unknown28,
		surface_unknown29,
		surface_luminance,
		surface_puddle_edge,
		surface_wetness,
		surface_unknown33, // SAT only
		surface_unknown34,
		surface_unknown35, // three values
		surface_unknown38 = surface_unknown35 + 3, // integer
		surface_type,
		surface_world_normal_x, // three values
		surface_transmission_red = surface_world_normal_x + 3,
		surface_field_count = surface_transmission_red + 3,
	};

	using surface_values = std::array<std::string, surface_field_count>;
	using slot_set = std::set<unsigned char>;
	using slot_map = std::map<unsigned char, unsigned char>;

	enum class shader_game : std::uint8_t
	{
		t10,
		sat,
	};

	struct buffer_entry
	{
		unsigned int offset;
		unsigned char slot;
		bool texture;
	};

	struct buffer_layout
	{
		std::vector<buffer_entry> entries;
		unsigned int stride;
		unsigned int layer_count;
	};

	struct buffer_slots
	{
		slot_set constants;
		slot_set textures;
		slot_set layer_constants; // first layer slots with an indexed load
		slot_set layer_textures;
	};

	struct buffer_address
	{
		unsigned int offset;
		std::string layer;
		bool known;
	};

	struct surface_shader
	{
		std::unique_ptr<dxil::function_text> function;
		std::vector<dxil::signature_element> inputs;
		surface_values surface;
		std::size_t position;
		buffer_slots slots;
		bool coat; // lights a second surface with its own layers
	};

	struct material_shader : surface_shader
	{
		dxil::code_slice code;
		buffer_layout layout;
		bool specular_occlusion;
		bool sharpened_probes;
		bool squared_decal_masks;
		bool unlit;
		std::array<std::string, 4> output; // unlit color
	};

	struct shared_resource
	{
		std::string declaration;
		std::string properties;
		std::set<std::string> types;
	};

	using resource_key = std::tuple<dxil::resource_class, int, int, int>; // kind, space, register
	using shared_resources = std::map<resource_key, shared_resource>;

	struct ambient_visibility
	{
		std::size_t block;
		dxil::value_map unoccluded; // value, value without material occlusion
	};

	struct lighting_shader : surface_shader
	{
		dxil::code_slice prelude;
		shared_resources shared;
		dxil::decal_mask_term decal_masks;
		ambient_visibility ambient;
		std::vector<dxil::probe_gloss> probe_glosses;
	};

	struct slot_route
	{
		slot_map constants;
		slot_map textures;
		slot_map layer_constants;
		slot_map layer_textures;
		buffer_layout layout;
	};

	buffer_layout make_source_layout(const MaterialBufferLayout& source);
	buffer_layout make_target_layout(const std::array<unsigned int, 8>& masks, unsigned int layer_count);
	material_shader read_material_shader(std::string_view container, const buffer_layout& layout, bool blended);
	lighting_shader read_lighting_shader(std::string_view container, const buffer_layout& layout);
	buffer_slots read_buffer_slots(std::string_view container, const buffer_layout& layout);
	std::optional<std::size_t> get_splice_cost(const material_shader& material, const lighting_shader& lighting);
	shared_resources read_shared_resources(const lighting_shader& shader);
	std::string splice_shader(const material_shader& material, const lighting_shader& lighting, const slot_route& route);
}
