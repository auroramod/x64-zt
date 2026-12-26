#pragma once

#include "dxil_text.hpp"

namespace dxil
{
	using value_resolver = std::function<std::string(const std::string&)>;

	struct code_slice
	{
		value_set values;
		std::vector<std::size_t> blocks;
		std::unordered_set<std::size_t> live_branches;
		std::map<std::size_t, std::size_t> joins;
		std::size_t last_block;
	};

	struct ambient_term
	{
		value_map unoccluded; // value, value without material occlusion
		value_set diffuse;
		bool specular_only;
	};

	value_set collect_values(const function_text& function, const std::vector<std::string>& roots, const value_resolver& resolve = {});
	code_slice slice_values(const function_text& function, const std::vector<std::string>& roots, const value_resolver& resolve = {});
	code_slice slice_block(const function_text& function, std::size_t last_block, const std::vector<std::string>& roots, const value_resolver& resolve = {});
	std::vector<const instruction*> find_users(const function_text& function, const std::string& value);
	std::string copy_types(const function_text& source, const function_text& target);
	std::string copy_declarations(const function_text& source, const function_text& target, const std::set<std::string>& operations);

	bool is_normal_length(const function_text& function, const instruction& entry);
	std::size_t find_decal_mask_block(const function_text& function);
	std::vector<std::string> read_surface_values(const function_text& function, std::size_t mask_block);
	std::string find_coverage(const function_text& function, std::size_t mask_block);
	ambient_term find_ambient_term(const function_text& function);
	std::string write_ambient_instruction(const ambient_term& ambient, const instruction& entry, const std::function<std::string(const std::string&)>& replace);

	template <typename T>
	void for_each_instruction(const function_text& function, T&& callback)
	{
		for (const auto& block : function.blocks)
		{
			for (const auto& entry : block.instructions)
			{
				callback(entry);
			}
		}
	}
}
