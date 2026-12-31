#include <std_include.hpp>
#include "map_script.hpp"
#include "common_scripts.hpp"
#include "script_text.hpp"
#include "../script.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			bool is_team_block(const std::string& statement)
			{
				static const std::regex block_expr(R"re(^(switch|if|else)\b)re", std::regex::icase);
				static const std::regex string_expr(R"re("[^"]*")re");
				static const std::regex word_expr(R"re([a-z_]\w*)re");
				static const std::unordered_set<std::string> allowed = {"switch", "if", "else", "case", "default", "break", "level", "gametype", "game"};

				if (!std::regex_search(statement, block_expr))
				{
					return false;
				}

				const auto text = std::regex_replace(utils::string::to_lower(statement), string_expr, "");
				return std::all_of(std::sregex_iterator(text.begin(), text.end(), word_expr), std::sregex_iterator(),
					[&](const std::smatch& word) { return allowed.contains(word.str()); });
			}

			std::vector<std::string> read_reverbs(const script_text::function_map& functions, const std::string& statement)
			{
				static const std::regex call_expr(R"re(^(\w+)\s*\(\s*\)\s*;$)re");
				static const std::regex reverb_expr(R"re(^maps\\mp\\_audio::add_reverb\s*\([^()]*\)\s*;$)re", std::regex::icase);

				std::smatch match;
				const auto function = std::regex_match(statement, match, call_expr) ? functions.find(utils::string::to_lower(match[1].str())) : functions.end();
				if (function == functions.end())
				{
					return {};
				}

				const auto statements = script_text::split_statements(function->second.body);
				const auto is_reverb = [](const std::string& value) { return std::regex_match(value, reverb_expr); };
				return std::ranges::all_of(statements, is_reverb) ? statements : std::vector<std::string>();
			}

			bool read_called_functions(const script_text::function_map& functions, const std::string& name, script_text::function_map& called)
			{
				static const std::regex path_expr(R"re([\w\\]+\s*::)re");
				static const std::unordered_set<std::string> keywords = {"if", "while", "for", "foreach", "switch", "return", "wait", "waittill", "notify", "endon", "isdefined"};

				const auto function = functions.find(name);
				if (function == functions.end())
				{
					return keywords.contains(name) || script::is_engine_function(name);
				}

				if (!called.insert(*function).second)
				{
					return true;
				}

				const auto names = script_text::read_local_names(function->second.body);
				return !std::regex_search(function->second.body, path_expr)
					&& std::ranges::all_of(names, [&](const std::string& local_name) { return read_called_functions(functions, local_name, called); });
			}

			script_text::function_map read_started_functions(const script_text::function_map& functions, const std::string& statement)
			{
				static const std::regex call_expr(R"re(^(?:thread\s+)?(\w+)\s*\(\s*\)\s*;$)re", std::regex::icase);

				std::smatch match;
				script_text::function_map called;
				const auto is_converted = std::regex_match(statement, match, call_expr) && read_called_functions(functions, utils::string::to_lower(match[1].str()), called);
				return is_converted ? called : script_text::function_map();
			}
		}

		std::string convert_main(const std::string& map, const std::string& source, const bool has_barrel_script, const bool has_pipe_script,
			const common_scripts& common, script_assets& assets)
		{
			static const std::regex setup_expr(R"re(^(maps\\(mp|createart)\\(\w+_(precache|art|fog|fx)|_load|_destructible_dlc2?)::main\s*\(\s*\)|setexpfog\s*\(.*|visionsetnaked\s*\(.*);$)re", std::regex::icase);
			static const std::regex minimap_expr(R"re(^maps\\mp\\_compass::setupminimap\s*(\(.*\);)$)re", std::regex::icase);
			static const std::regex ambient_expr(R"re(^ambientplay\s*\(\s*"([^"]+)".*\);$)re", std::regex::icase);
			static const std::regex keep_expr(R"re(^(setdvar\s*\(\s*"\w+"\s*,[^()]*\)|game\s*\[\s*"(attackers|defenders)"\s*\]\s*=\s*"\w+")re"
				R"re(|level\.\w+\s*=\s*([\d.]+|"[^"]*"|true|false))\s*;$)re", std::regex::icase);
			static const std::regex barrels_expr(R"re(^maps\\mp\\_explosive_barrels::main\s*\(\s*\)\s*;$)re", std::regex::icase);

			auto text = std::format("main()\n{{\n\tmaps\\mp\\{0}_precache::main();\n\tmaps\\createart\\{0}_art::main();\n\tmaps\\mp\\{0}_fx::main();\n", map);
			text += has_barrel_script ? "\tmaps\\mp\\_explosive_barrels::main();\n" : "";
			text += "\tmaps\\mp\\_load::main();\n";
			text += has_pipe_script ? "\n\tif ( !level.createfx_enabled )\n\t\tthread common_scripts\\_pipes::main();\n\n" : "";

			const auto functions = script_text::read_functions(source);
			script_text::function_map started_functions;
			auto after_team_block = false;
			for (const auto& statement : script_text::read_main_statements(source))
			{
				const auto keep_block = is_team_block(statement) && (after_team_block || !statement.starts_with("else"));
				after_team_block = keep_block;

				std::smatch match;
				if (std::regex_match(statement, setup_expr) || (has_barrel_script && std::regex_match(statement, barrels_expr)))
				{
					continue;
				}

				if (const auto reverbs = read_reverbs(functions, statement); !reverbs.empty())
				{
					for (const auto& reverb : reverbs)
					{
						text += "\t" + reverb + "\n";
					}
				}
				else if (std::regex_match(statement, match, minimap_expr))
				{
					text += std::format("\tmaps\\mp\\_compass::setupminimap{}\n", match[1].str());
				}
				else if (std::regex_match(statement, match, ambient_expr))
				{
					assets.looping_sounds.insert(match[1].str());
					text += "\t" + statement + "\n";
				}
				else if (std::regex_match(statement, keep_expr) || keep_block)
				{
					text += "\t" + statement + "\n";
				}
				else if (const auto started = read_started_functions(functions, statement); !started.empty())
				{
					started_functions.insert(started.begin(), started.end());
					text += "\t" + statement + "\n";
				}
				else
				{
					ZONETOOL_WARNING("map script \"%s\": \"%s\" is not converted", map.data(), script_text::trim(statement.substr(0, statement.find('\n'))).data());
				}
			}

			text += "}\n";
			for (const auto& [name, function] : started_functions)
			{
				collect_source_assets(function.body, common, assets);
				text += convert_source(script_text::write_function(name, function), common);
			}

			return text;
		}

		std::vector<model_anim> read_model_anims(const std::map<std::string, std::string>& scripts)
		{
			static const std::regex anim_expr(R"re(\b(\w+)\s*=\s*"([^"]+)"\s*;|level\.anim_prop_models\s*\[\s*("?\w+"?)\s*\]\s*\[\s*"([^"]+)"\s*\]\s*=\s*"([^"]+)"\s*;)re", std::regex::icase);

			std::vector<model_anim> anims;
			for (const auto& source : scripts | std::views::values)
			{
				if (source.find("anim_prop_models") == std::string::npos)
				{
					continue;
				}

				std::unordered_map<std::string, std::string> variables;
				for (auto it = std::sregex_iterator(source.begin(), source.end(), anim_expr); it != std::sregex_iterator(); ++it)
				{
					const auto& match = *it;
					if (match[1].matched)
					{
						variables[match[1].str()] = match[2].str();
						continue;
					}

					const auto variable = variables.find(match[3].str());
					anims.emplace_back(variable == variables.end() ? script_text::unquote(match[3].str()) : variable->second, match[4].str(), match[5].str());
				}
			}

			return anims;
		}

		std::string write_precache(const std::string& map, const map_sources& sources, const std::vector<model_anim>& anims, const std::set<std::string>& converted_types)
		{
			std::string text = "main()\n{\n\tif ( !isdefined( level.anim_prop_models ) )\n\t\tlevel.anim_prop_models = [];\n\n";
			for (const auto& [model, key, anim] : anims)
			{
				text += std::format("\tlevel.anim_prop_models[ \"{}\" ][ \"{}\" ] = \"{}\";\n", model, key, anim);
			}

			for (const auto& model : sources.animated_models)
			{
				if (std::ranges::none_of(anims, [&](const model_anim& entry) { return utils::string::to_lower(entry.model) == model; }))
				{
					ZONETOOL_WARNING("map script \"%s\": animated model \"%s\" has no anim in the source scripts", map.data(), model.data());
				}
			}

			for (const auto& type : sources.destructible_types)
			{
				if (converted_types.contains(type))
				{
					text += std::format("\tcommon_scripts\\utility::add_destructible_type_function( \"{}\", destructible_scripts\\{}::main );\n", type, utils::string::to_lower(type));
					continue;
				}

				ZONETOOL_WARNING("map script \"%s\": destructible type \"%s\" is static, its script is not converted", map.data(), type.data());
				text += std::format("\tcommon_scripts\\utility::add_destructible_type_function( \"{}\", ::static_destructible );\n", type);
			}

			text += "\n\tforeach ( model in getentarray( \"animated_model\", \"targetname\" ) )\n\t\tmodel play_model_anim();\n}\n\n"; // before the first snapshot (0x1404225C0)
			text += "play_model_anim()\n{\n\tif ( isdefined( self.animation ) )\n\t\tself scriptmodelplayanim( self.animation );\n"
				"\telse if ( isdefined( level.anim_prop_models[ self.model ] ) )\n\t\tself scriptmodelplayanim( common_scripts\\utility::random( level.anim_prop_models[ self.model ] ) );\n}\n\n";
			return text + "static_destructible()\n{\n}\n";
		}
	}
}
