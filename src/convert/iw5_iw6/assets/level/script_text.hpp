#pragma once
#include "../../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace script_text
	{
		struct function
		{
			std::vector<std::string> parameters;
			std::string body;
		};

		struct call
		{
			std::string name;
			std::vector<std::string> arguments;
		};

		using function_map = std::map<std::string, function>;
		using value_list = std::vector<std::pair<std::string, std::string>>;

		std::string trim(const std::string& value);
		std::string unquote(const std::string& value);
		std::vector<std::string> split_arguments(const std::string& text);
		std::string join_arguments(const std::vector<std::string>& arguments);
		std::vector<std::string> split_statements(const std::string& body);
		function_map read_functions(const std::string& source);
		std::vector<call> read_calls(const std::string& text);
		std::set<std::string> read_local_names(const std::string& text);
		std::vector<std::string> read_main_statements(const std::string& source);
		std::string write_function(const std::string& name, const function& function);
		std::string find_value(const value_list& values, std::string_view key);
	}
}
