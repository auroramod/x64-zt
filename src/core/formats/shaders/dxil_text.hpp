#pragma once

#include "dxil_rebind.hpp"

namespace dxil
{
	struct phi_input
	{
		std::string value;
		std::string block;
	};

	struct instruction
	{
		std::string result;
		std::string body;
		std::string operation;
		std::vector<std::string> arguments;
		std::vector<std::string> operands;
		std::vector<phi_input> inputs;
		std::vector<std::string> targets;
		std::size_t block;
		std::size_t position;

		bool is_call(std::string_view name) const;
		std::string_view argument(std::size_t index) const;
	};

	struct basic_block
	{
		std::string name;
		std::vector<instruction> instructions;
		std::vector<std::size_t> successors;
	};

	struct signature_element
	{
		std::string name;
		std::string mask;
	};

	using value_set = std::unordered_set<std::string>;
	using value_map = std::unordered_map<std::string, std::string>;

	struct function_text
	{
		std::string header;
		std::string definition;
		std::string footer;
		std::vector<basic_block> blocks;
		std::unordered_map<std::string, const instruction*> values;
		std::unordered_map<std::string, std::vector<const instruction*>> users;

		const instruction* find(const std::string& value) const;
		std::vector<signature_element> read_signature(std::string_view name) const;
		std::vector<std::vector<bool>> read_dominators() const;
	};

	std::unique_ptr<function_text> parse_function(std::string_view text);
	std::string replace_values(std::string_view text, const std::function<std::string(const std::string&)>& replace);
	std::vector<std::pair<resource_binding, std::int32_t>> read_bindings(std::string_view text);
	std::string optimize(std::string_view text);
}
