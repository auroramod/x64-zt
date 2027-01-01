#pragma once

#include "d3d9_shader.hpp"
#include "dxbc_analysis.hpp"

namespace sm3_to_dxbc
{
	using semantic = std::pair<d3d9_shader::usage, std::uint8_t>;
	using constant_value = std::variant<dxbc::literal_row, dxbc::operand_t>;

	struct sampler_binding
	{
		std::uint32_t texture;
		std::uint32_t sampler;
		bool comparison;
		std::function<void(alys::shader::assembler&, std::uint32_t)> adapt; // changes the sampled temp
		std::optional<dxbc::operand_t> value; // replaces the sample
	};

	struct bindings
	{
		std::map<std::uint16_t, constant_value> constants;
		std::map<std::uint16_t, sampler_binding> samplers;
		std::map<semantic, dxbc::operand_t> inputs;
		std::map<semantic, dxbc::operand_t> outputs;
		std::optional<dxbc::operand_t> color;
		std::uint32_t first_temp;
	};

	struct resources
	{
		std::map<std::uint32_t, std::uint32_t> textures; // dimension of each slot
		std::map<std::uint32_t, bool> samplers; // comparison
	};

	struct fragment
	{
		dxbc::instruction_list code;
		resources used;
		std::uint32_t next_temp;
	};

	struct signature_entry
	{
		std::string name;
		std::uint32_t semantic_index;
		std::uint32_t register_;
		std::uint8_t mask;
	};

	struct program_layout
	{
		std::vector<signature_entry> inputs;
		std::vector<signature_entry> outputs;
		std::map<std::uint32_t, std::uint32_t> buffer_sizes; // of dynamically indexed buffers
	};

	struct texcoord_decode
	{
		std::array<std::uint8_t, 4> components;
		bool is_negative;
		bool has_offset;
	};

	std::map<std::size_t, texcoord_decode> find_texcoord_decodes(const d3d9_shader::program& program);
	bool is_unit_vector_decode(const d3d9_shader::program& program, const d3d9_shader::instruction& instruction);
	fragment translate(const d3d9_shader::program& program, const bindings& bindings);
	void merge(resources& target, const resources& source);
	std::string build(alys::shader::shader_type type, const program_layout& layout, dxbc::instruction_list code, const resources& used,
		const std::string& name);
}
