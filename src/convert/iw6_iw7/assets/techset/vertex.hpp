#pragma once

#include "stage.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	enum iw6_stream_destination : std::uint8_t
	{
		IW6_STREAM_DST_TEXCOORD_0 = 6,
	};

	enum iw6_vertex_input : std::uint32_t
	{
		IW6_VERTEX_LIGHTING_INPUT = 4, // TEXCOORD semantic, x: sun visibility
	};

	struct vertex_component
	{
		std::uint32_t register_;
		std::uint32_t component;
	};

	enum class vertex_source : std::uint8_t
	{
		streams,
		effect_mesh, // streams with a packed frame blend
		effect_quads, // buffer of the engine
	};

	struct vertex_options
	{
		bool shaded;
		bool model;
		bool instanced;
		vertex_source source;
	};

	struct vertex_outputs
	{
		std::uint32_t position; // relative to the eye
		std::uint32_t position_index; // of the TEXCOORD semantic
		std::optional<vertex_component> fog;
		std::optional<vertex_component> probe; // index
		std::optional<vertex_component> sun_visibility;
		std::vector<vertex_component> sun_shares; // of a shader that has no normal, position.w is its visibility
	};

	struct ambient_light
	{
		std::uint32_t visibility; // temp, w
		std::vector<vertex_component> sun_shares;
	};

	std::optional<vertex_outputs> convert_vertex(shader_stage& stage, const vertex_options& options);
	target::MaterialVertexDeclaration* convert_vertex_decl(const MaterialVertexDeclaration* source, utils::memory::allocator& allocator, shader_stage* reader = nullptr);
}
