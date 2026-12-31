#pragma once

#include "pixel.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	enum class pass_role : std::uint8_t
	{
		prepass,
		shadow,
		sky,
		unlit,
		lit,
	};

	struct native_pass
	{
		pass_role role;
		bool instanced;
		std::uint32_t source_type; // IW6 technique
		const MaterialTechnique* source;
		std::shared_ptr<shader_stage> vertex;
		std::shared_ptr<shader_stage> pixel;
		target::MaterialVertexDeclaration* vertex_decl;
		bool from_shaded; // depth pass of a surface that has a shaded technique only
	};

	enum class surface_geometry : std::uint8_t
	{
		world,
		model,
		vertex_lit_model,
		effect_quad,
		effect_mesh,
		effect_trail,
		effect_cloud,
	};

	struct surface_variant
	{
		blend_kind blend;
		pixel_output output;
		bool opaque;
		bool dual_source;
		bool hidden; // casts a shadow only
		bool sky;
		bool post_fog; // blended, fogged by a later pass
		bool scene_lit; // sprite with a share of the scene light

		auto operator<=>(const surface_variant&) const = default;
	};

	struct native_techset
	{
		std::string name;
		surface_geometry geometry;
		surface_variant variant;
		std::uint8_t vertex_format;
		std::vector<native_pass> passes;
		std::map<std::uint32_t, std::uint32_t> slots; // pass by IW7 technique
	};

	struct state_definition
	{
		std::array<std::uint32_t, 6> load_bits;
		std::array<std::uint64_t, 14> depth_stencil_bits;
		std::array<std::uint32_t, 4> blend_bits;
		std::uint8_t rasterizer_state;
	};

	struct packed_constants
	{
		std::map<std::uint32_t, constant_row> rows; // first row by IW7 code constant
		std::array<std::uint32_t, 3> sizes; // rows by buffer
	};

	bool is_shaded(pass_role role);
	bool is_effect(surface_geometry geometry);
	bool is_distortion(const MaterialTechnique* technique);
	const GfxStateBits* get_shaded_state(const Material* asset);
	state_definition make_state(const Material* asset, const native_techset& techset, const native_pass& pass);
	std::optional<state_definition> make_2d_state(const Material* asset, bool is_depth_tested);
	const native_techset* convert(const Material* asset, std::optional<surface_geometry> effect = {}, bool scene_lit = false);
}
