#pragma once

#include "light_setup.hpp"
#include "shader_args.hpp"

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	using slot_map = std::unordered_map<std::uint16_t, std::uint16_t>;
	using declaration_map = std::map<std::uint32_t, dxbc::instruction_t>;

	struct merge_data_t
	{
		std::uint32_t type;
		const MaterialTechnique* tech;
		slot_map dest_map[shader_type_count][cb_index_t::count];
		slot_map resource_map[shader_type_count];
		slot_map sampler_map[shader_type_count];
	};

	struct merge_stage_t
	{
		shader_type_e type;
		std::uint32_t cb_sizes[cb_index_t::count];
	};

	struct light_variant_t
	{
		std::string code;
		dxbc::instruction_list instructions;
		std::vector<light_setup_t> setups;
		bool is_fallback;
	};

	struct light_dests_t
	{
		std::uint32_t types;
		std::uint32_t shadow_types;
		std::uint32_t count;
	};

	struct merged_args_t
	{
		converted_args_t args;
		std::uint8_t sampler_flags;
		std::uint16_t next_rows[cb_index_t::count];
		std::uint16_t next_resource;
		std::uint16_t next_sampler;
	};

	struct light_group_t
	{
		zonetool::h1::MaterialTechniqueType dest;
		zonetool::h1::MaterialTechniqueType cucoloris_dest;
		std::vector<std::uint32_t> types;
		std::vector<std::uint32_t> cucoloris_types;
	};

	void merge_light_techniques(const MaterialTechniqueSet* asset, zonetool::h1::MaterialTechniqueSet* new_asset, utils::memory::allocator& allocator);
	void fill_light_techniques(zonetool::h1::MaterialTechniqueSet* asset);
}
