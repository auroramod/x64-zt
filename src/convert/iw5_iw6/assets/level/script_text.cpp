#include <std_include.hpp>
#include "script_text.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace script_text
	{
		namespace
		{
			std::size_t find_closing(const std::string& text, const std::size_t start, const char open, const char close)
			{
				auto depth = 0;
				auto quoted = false;
				for (auto i = start; i < text.size(); i++)
				{
					quoted ^= text[i] == '"';
					if (quoted)
					{
						continue;
					}

					depth += (text[i] == open) - (text[i] == close);
					if (!depth)
					{
						return i;
					}
				}

				return text.size();
			}
		}

		std::string trim(const std::string& value)
		{
			const auto start = value.find_first_not_of(" \t\r\n");
			return start == std::string::npos ? std::string() : value.substr(start, value.find_last_not_of(" \t\r\n") - start + 1);
		}

		std::string unquote(const std::string& value)
		{
			return value.size() >= 2 && value.starts_with('"') && value.ends_with('"') ? value.substr(1, value.size() - 2) : value;
		}

		std::vector<std::string> split_arguments(const std::string& text)
		{
			std::vector<std::string> arguments(1);
			auto depth = 0;
			auto quoted = false;
			for (const auto c : text)
			{
				quoted ^= c == '"';
				depth += quoted ? 0 : (c == '(') - (c == ')');
				if (c == ',' && !depth && !quoted)
				{
					arguments.emplace_back();
					continue;
				}

				arguments.back() += c;
			}

			std::ranges::transform(arguments, arguments.begin(), trim);
			return arguments;
		}

		std::string join_arguments(const std::vector<std::string>& arguments)
		{
			std::string text;
			for (const auto& argument : arguments)
			{
				text += (text.empty() ? "" : ", ") + argument;
			}

			return text;
		}

		std::vector<std::string> split_statements(const std::string& body)
		{
			std::vector<std::string> statements;
			std::string statement;
			auto depth = 0;
			auto quoted = false;
			for (const auto c : body)
			{
				statement += c;
				quoted ^= c == '"';
				if (quoted)
				{
					continue;
				}

				depth += (c == '{' || c == '(') - (c == '}' || c == ')');
				if (!depth && (c == ';' || c == '}'))
				{
					statements.emplace_back(trim(statement));
					statement.clear();
				}
			}

			return statements;
		}

		function_map read_functions(const std::string& source)
		{
			static const std::regex header_expr(R"re(\b(\w+)\s*\(([^(){};"]*)\)\s*\{)re");

			function_map functions;
			std::smatch match;
			for (auto start = source.begin(); std::regex_search(start, source.end(), match, header_expr);)
			{
				const auto open = static_cast<std::size_t>(match[0].second - source.begin()) - 1;
				const auto close = find_closing(source, open, '{', '}');
				functions[utils::string::to_lower(match[1].str())] = {split_arguments(match[2].str()), source.substr(open + 1, close - open - 1)};
				start = source.begin() + std::min(close + 1, source.size());
			}

			return functions;
		}

		std::vector<call> read_calls(const std::string& text)
		{
			static const std::regex call_expr(R"re("[^"]*"|\b(\w+)\s*\()re");

			std::vector<call> calls;
			for (auto it = std::sregex_iterator(text.begin(), text.end(), call_expr); it != std::sregex_iterator(); ++it)
			{
				if ((*it)[1].matched)
				{
					const auto open = static_cast<std::size_t>(it->position() + it->length()) - 1;
					calls.push_back({utils::string::to_lower((*it)[1].str()), split_arguments(text.substr(open + 1, find_closing(text, open, '(', ')') - open - 1))});
				}
			}

			return calls;
		}

		std::set<std::string> read_local_names(const std::string& text)
		{
			static const std::regex name_expr(R"re("[^"]*"|[\w\\]+\s*::\s*\w+|::\s*(\w+)|\b(\w+)\s*\()re");

			std::set<std::string> names;
			for (auto it = std::sregex_iterator(text.begin(), text.end(), name_expr); it != std::sregex_iterator(); ++it)
			{
				if (const auto name = (*it)[1].str() + (*it)[2].str(); !name.empty())
				{
					names.insert(utils::string::to_lower(name));
				}
			}

			return names;
		}

		std::vector<std::string> read_main_statements(const std::string& source)
		{
			const auto functions = read_functions(source);
			const auto main_function = functions.find("main");
			return main_function == functions.end() ? std::vector<std::string>() : split_statements(main_function->second.body);
		}

		std::string write_function(const std::string& name, const function& function)
		{
			return std::format("\n{}( {} )\n{{{}}}\n", name, join_arguments(function.parameters), function.body);
		}

		std::string find_value(const value_list& values, const std::string_view key)
		{
			const auto value = std::ranges::find(values, key, &std::pair<std::string, std::string>::first);
			return value == values.end() ? std::string() : value->second;
		}
	}
}
