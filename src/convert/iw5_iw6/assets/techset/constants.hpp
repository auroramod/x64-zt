#pragma once
#include "../../include.hpp"

#include <core/formats/shaders/sm3_to_dxbc.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		enum constant_buffer : std::uint32_t
		{
			CB_PER_PRIM = 0,
			CB_PER_OBJECT = 1,
			CB_STABLE = 2,
			CB_MATERIAL = 3,
			CB_INSTANCE_WORLD = 6,
			CB_INSTANCE_LIGHTING = 7,
		};

		struct light_slot
		{
			std::uint32_t index;
			bool is_dynamic; // dynamic branching array
		};

		struct constant_range
		{
			std::uint32_t constant;
			std::uint32_t buffer;
			std::uint32_t row;
			std::uint32_t count;
		};

		struct register_map
		{
			std::map<std::uint32_t, std::uint32_t> vertex_rows; // by constant name hash
			std::map<std::uint32_t, std::uint32_t> pixel_rows;
			std::map<std::uint32_t, std::uint32_t> material_textures; // by texture name hash
			std::map<std::uint32_t, std::uint32_t> material_samplers;
			std::map<std::uint32_t, std::uint32_t> code_textures;
			std::map<std::uint32_t, std::uint32_t> code_samplers;
		};

		struct shader_program
		{
			std::string name;
			std::string code;
			dxbc::resource_usage usage;
			bool uses_ambient; // shares its register with the lighting coords
		};

		struct pass_arguments
		{
			std::vector<zonetool::iw6::MaterialShaderArgument> per_prim;
			std::vector<zonetool::iw6::MaterialShaderArgument> per_object;
			std::vector<zonetool::iw6::MaterialShaderArgument> stable;
			std::array<std::uint32_t, 3> buffer_sizes;
			std::uint8_t custom_sampler_flags;
			bool has_material_constants;
		};

		std::uint32_t convert_code_texture(std::uint32_t texture, const light_slot& light);
		std::uint32_t get_sampler_source(std::uint32_t texture);
		constant_range find_constant_range(std::uint32_t constant, bool is_dynamic);
		dxbc::operand_t constant_operand(std::uint32_t constant, std::uint32_t row, bool is_dynamic);
		std::uint32_t get_light_constant(std::uint32_t constant, const light_slot& light);
		sm3_to_dxbc::constant_value bind_code_constant(const MaterialShaderArgument& argument, std::uint32_t row, const light_slot& light, bool drops_fog);
		void add_pass_registers(register_map& registers, const MaterialPass& pass);
		void assign_registers(register_map& registers, bool has_light_pairs);
		shader_program make_program(const char* source_name, std::string code);
		pass_arguments create_arguments(const register_map& registers, const shader_program& vertex, const shader_program& pixel, bool is_dynamic);
		std::uint32_t argument_count(const MaterialPass& pass);
	}
}
