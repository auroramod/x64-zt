#include <std_include.hpp>
#include "destructibles.hpp"

#include <iw5_iw6/assets/level/script_text.hpp>

namespace zonetool::iw3::converter::iw6
{
	namespace destructibles
	{
		namespace
		{
			namespace script_text = zonetool::iw5::converter::iw6::script_text;

			std::string convert_call(const std::string& name, std::vector<std::string> arguments, const bool is_base_part)
			{
				if (name == "anim")
				{
					return is_base_part ? R"(common_scripts\_destructible::destructible_function( ::explodeanim );)" : ""; // iw3 mp plays no xanims
				}

				if (name == "explode")
				{
					arguments.insert(arguments.begin() + 3, arguments[2]); // rangeMP
				}
				else
				{
					if (name == "create")
					{
						arguments.insert(arguments.begin() + 1, "\"tag_body\"");
					}

					if (arguments.size() > 3)
					{
						arguments[3] = "undefined"; // noDraw, iw6 validAttackers
					}
				}

				return std::format("destructible_{}( {} );", name, script_text::join_arguments(arguments));
			}
		}

		std::string convert_names(const std::string& source)
		{
			static const std::regex path_expr(R"re(maps\\mp\\_destructible)re");
			static const std::regex target_expr(R"re("destructible"(?=\s*,\s*"targetname"))re");
			static const std::regex physics_expr(R"re(\bphysicslaunch(?=\s*\())re", std::regex::icase); // iw3 engine name

			auto result = std::regex_replace(source, path_expr, R"(common_scripts\_destructible)");
			result = std::regex_replace(result, target_expr, "\"destructible_vehicle\"");
			return std::regex_replace(result, physics_expr, "physicslaunchclient");
		}

		std::string convert_types(const std::string& types, const std::string& destructible)
		{
			static const std::regex call_expr(R"re(\bdestructible_(create|part|state|explode|anim)\s*\(([^()]*)\)\s*;)re");

			std::string result;
			auto is_base_part = false;
			auto start = types.begin();
			for (auto it = std::sregex_iterator(types.begin(), types.end(), call_expr); it != std::sregex_iterator(); ++it)
			{
				const auto name = (*it)[1].str();
				is_base_part = name == "create" || (is_base_part && name != "part");
				result.append(start, (*it)[0].first);
				result += convert_call(name, script_text::split_arguments((*it)[2].str()), is_base_part);
				start = (*it)[0].second;
			}

			result = convert_names(result.append(start, types.end()));
			const auto functions = script_text::read_functions(destructible);
			const auto explode_anim = functions.find("explodeanim");
			return explode_anim == functions.end() ? result : result + script_text::write_function(explode_anim->first, explode_anim->second);
		}
	}
}
