#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	enum shader_type_flag_e : std::uint8_t
	{
		shader_flag_vertex_shader = 0x2,
		shader_flag_hull_shader = 0x4,
		shader_flag_domain_shader = 0x8,
		shader_flag_pixel_shader = 0x10,
	};

	enum shader_type_e : std::uint32_t
	{
		shader_type_vertex_shader = 0,
		shader_type_hull_shader = 2,
		shader_type_domain_shader = 3,
		shader_type_pixel_shader = 4,
		shader_type_count,
	};

	enum cb_index_t
	{
		primitive = 0,
		object = 1,
		stable = 2,
		stable_material = 3,
		count
	};

	struct converted_args_t
	{
		std::vector<zonetool::h1::MaterialShaderArgument> prim_args;
		std::vector<zonetool::h1::MaterialShaderArgument> obj_args;
		std::vector<zonetool::h1::MaterialShaderArgument> stable_args;
	};

	std::uint16_t get_arg_rows(const zonetool::h1::MaterialShaderArgument& arg);
	std::uint16_t get_next_free_dest(const std::vector<zonetool::h1::MaterialShaderArgument>& args);
	void calculate_cb_sizes(const zonetool::h1::MaterialPass& pass, std::uint32_t* cb_sizes, shader_type_flag_e shader_flag);

	void add_const_arg(std::uint8_t shader, std::uint16_t dest, std::uint16_t index, std::vector<zonetool::h1::MaterialShaderArgument>& args);
	void add_missing_stable_dests(const MaterialPixelShader* shader, std::vector<zonetool::h1::MaterialShaderArgument>& stable_args, utils::memory::allocator& allocator);
	converted_args_t convert_args(const MaterialTechnique* technique, const MaterialPass& pass, std::uint32_t tech_index, utils::memory::allocator& allocator);
	void set_pass_args(zonetool::h1::MaterialPass& pass, converted_args_t& args, utils::memory::allocator& allocator);

	unsigned int convert_custom_buffer_flags(unsigned int flags, const char* technique_name);
	void copy_pass_zone_fields(const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass);
}
