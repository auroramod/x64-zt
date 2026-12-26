#include <std_include.hpp>
#include "destructibles.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace destructibles
	{
		namespace
		{
			using variables = std::map<std::string, std::string>;

			std::string replace_words(const std::string& text, const variables& values)
			{
				static const std::regex word_expr(R"re("[^"]*"|\b[a-z_]\w*\b)re", std::regex::icase);

				std::string result;
				auto start = text.begin();
				for (auto it = std::sregex_iterator(text.begin(), text.end(), word_expr); it != std::sregex_iterator(); ++it)
				{
					const auto value = values.find(it->str());
					result.append(start, (*it)[0].first);
					result += value == values.end() ? it->str() : value->second;
					start = (*it)[0].second;
				}

				return result.append(start, text.end());
			}

			std::string evaluate(const std::string& text, const variables& values)
			{
				static const std::regex concat_expr(R"re("([^"]*)"\s*\+\s*(?:"([^"]*)"|(\d+)))re");

				auto result = replace_words(text, values);
				while (std::regex_search(result, concat_expr))
				{
					result = std::regex_replace(result, concat_expr, "\"$1$2$3\"");
				}

				return result;
			}

			std::string convert_anims(const std::string& body)
			{
				static const std::regex tree_expr(R"re(#animtree|\bget_precached_animtree\s*\([^()]*\))re", std::regex::icase);
				static const std::regex precached_expr(R"re(\bget_precached_anim\s*\(([^()]*)\))re", std::regex::icase);
				static const std::regex anim_expr(R"re(%(\w+))re");

				auto result = std::regex_replace(body, tree_expr, "undefined"); // mp plays mpAnim only
				result = std::regex_replace(result, precached_expr, "$1");
				return std::regex_replace(result, anim_expr, "\"$1\"");
			}

			std::optional<script_text::call> find_type_call(const script_text::function& make_type, const std::string& type)
			{
				const auto label = make_type.body.find(std::format("case \"{}\"", type));
				if (label == std::string::npos)
				{
					return {};
				}

				const auto calls = script_text::read_calls(make_type.body.substr(label, make_type.body.find("break", label) - label));
				if (calls.empty())
				{
					return {};
				}

				auto call = calls.front();
				for (auto& argument : call.arguments)
				{
					argument = evaluate(argument, {{make_type.parameters.front(), std::format("\"{}\"", type)}});
				}

				return call;
			}

			void convert_functions(const script_text::function_map& functions, const std::string& name, script_text::function_map& converted)
			{
				const auto function = functions.find(name);
				if (function == functions.end() || converted.contains(name))
				{
					return;
				}

				const auto body = convert_anims(function->second.body);
				converted[name] = {function->second.parameters, body};
				for (const auto& call : script_text::read_calls(body))
				{
					convert_functions(functions, call.name, converted);
				}
			}

			void collect_calls(const script_text::function_map& functions, const script_text::call& caller, std::vector<script_text::call>& result)
			{
				const auto& function = functions.at(caller.name);

				variables values;
				for (std::size_t i = 0; i < function.parameters.size(); i++)
				{
					values[function.parameters[i]] = i < caller.arguments.size() ? caller.arguments[i] : "undefined";
				}

				static const std::regex assign_expr(R"re((\w+)\s*=\s*([^=;][^;]*);)re");
				for (const auto& statement : script_text::split_statements(function.body))
				{
					std::smatch match;
					if (std::regex_match(statement, match, assign_expr))
					{
						values[match[1].str()] = evaluate(match[2].str(), values);
						continue;
					}

					for (const auto& call : script_text::read_calls(evaluate(statement, values)))
					{
						if (functions.contains(call.name))
						{
							collect_calls(functions, call, result);
						}
						else
						{
							result.emplace_back(call);
						}
					}
				}
			}

			std::string join(const std::vector<std::string>& values)
			{
				std::string text;
				for (const auto& value : values)
				{
					text += (text.empty() ? "" : ", ") + value;
				}

				return text;
			}
		}

		std::optional<converted_type> convert(const script_text::function_map& functions, const std::string& type)
		{
			const auto make_type = functions.find("maketype");
			const auto type_call = make_type == functions.end() ? std::nullopt : find_type_call(make_type->second, type);
			if (!type_call || !functions.contains(type_call->name))
			{
				return {};
			}

			script_text::function_map converted;
			convert_functions(functions, type_call->name, converted);

			converted_type result;
			result.source = std::format("main()\n{{\n\t{}( {} );\n}}\n", type_call->name, join(type_call->arguments));
			for (const auto& [name, function] : converted)
			{
				result.source += std::format("\n{}( {} )\n{{{}}}\n", name, join(function.parameters), function.body);
			}

			collect_calls(converted, *type_call, result.calls);
			return result;
		}
	}
}
