#pragma once
#include "constants.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		enum reserved_temp : std::uint32_t
		{
			TEMP_INSTANCE = 0,
			TEMP_WORLD = 1,
			TEMP_WORLD_VIEW_PROJECTION = 5,
			TEMP_LIGHTING = 9,
			TEMP_COUNT = 10,
		};

		struct vertex_options
		{
			bool drops_fog;
			bool is_model;
			bool is_instanced;
			std::optional<light_slot> sun;
		};

		struct vertex_program : shader_program
		{
			std::vector<d3d9_shader::declaration> inputs;
			std::set<sm3_to_dxbc::semantic> outputs;
		};

		const sm3_to_dxbc::semantic ambient_semantic{d3d9_shader::usage::texcoord, std::uint8_t{7}};

		std::uint32_t get_interpolator(const sm3_to_dxbc::semantic& semantic);
		const char* get_semantic_name(d3d9_shader::usage usage);
		bool samples_ambient(const MaterialPass& pass);
		bool uses_ambient(const MaterialPass& pass);
		vertex_program convert_vertex_shader(const MaterialPass& pass, const register_map& registers, const vertex_options& options);
		std::uint8_t get_precompiled_index(const vertex_program& program, const shader_program& pixel);
		bool can_instance(const vertex_program& program);
	}
}
