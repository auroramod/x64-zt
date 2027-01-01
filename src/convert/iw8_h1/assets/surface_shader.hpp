#pragma once
#include "../include.hpp"

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw8::converter::h1::surface_shader
{
	constexpr std::uint32_t material_buffer = 3;
	constexpr std::uint32_t stock_constant_rows = 8;

	struct surface
	{
		dxbc::instruction_list code; // o0 diffuse, o1 specular, o2 normal along tangent and bitangent, gloss, occlusion
		std::uint32_t texcoord;
		std::uint32_t temps;
		std::uint32_t constant_rows;
		std::set<std::uint32_t> textures;
		std::map<std::uint32_t, std::uint32_t> sampler_of_texture;
	};

	struct light_slots
	{
		std::optional<std::uint32_t> color;
		std::optional<std::uint32_t> normal;
		std::optional<std::uint32_t> specular;
		std::optional<std::uint32_t> occlusion;
	};

	struct joined
	{
		std::string bytecode;
		std::map<std::uint32_t, std::uint32_t> textures;
		std::map<std::uint32_t, std::uint32_t> samplers;
	};

	surface extract(const std::string& program);
	joined join(const surface& source, const std::string& light, const light_slots& slots, const std::set<std::uint32_t>& srgb_textures,
		std::set<std::uint32_t> bound_textures, std::set<std::uint32_t> bound_samplers);
}
