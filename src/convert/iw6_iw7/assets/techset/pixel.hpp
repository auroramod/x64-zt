#pragma once

#include "vertex.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	enum class blend_kind : std::uint8_t
	{
		replace, // also a blend by the source alpha
		premultiplied,
		additive,
		multiply,
		multiply_double,
	};

	enum class pixel_output : std::uint8_t
	{
		scene, // blends with the IW6 state
		premultiplied, // also writes the alpha to a second target
		additive,
		additive_by_alpha,
	};

	struct pixel_options
	{
		std::optional<vertex_outputs> vertex; // none for the sky and for effects without fog
		std::uint32_t screen_input;
		blend_kind blend;
		pixel_output output;
		bool opaque;
		bool dual_source;
		bool sky;
		bool fogged;
	};

	struct pixel_temps
	{
		std::uint32_t value;
		std::uint32_t coord;
		std::uint32_t output;
		std::uint32_t fog; // color, share of the surface
		std::uint32_t direction;
		std::uint32_t diffuse;
		std::uint32_t specular;
		std::uint32_t visibility; // sun, weight of the map lights
		std::uint32_t mask; // screen space sun shadow
	};

	void require_input(shader_stage& stage, const std::string& name, std::uint32_t index, std::uint32_t input, std::uint8_t mask);
	void emit_sun_visibility(alys::shader::assembler& a, const pixel_temps& temps, const alys::shader::operand_proxy::with_components& baked);
	bool has_discard(shader_stage& stage);
	void convert_pixel(shader_stage& stage, const pixel_options& options);
	void convert_alpha_test(shader_stage& stage);
	void keep_alpha_test(shader_stage& stage);
}
