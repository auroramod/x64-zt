#include <std_include.hpp>
#include "effects.hpp"
#include "common_scripts.hpp"
#include "../script.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			const std::unordered_map<std::string, std::vector<std::string>> createfx_keys =
			{
				{"LoopSound", {"soundalias"}},
				{"OneshotEffect", {"fxid", "delay", "soundalias"}},
				{"IntervalSound", {"delay_min", "delay_max", "soundalias"}},
				{"ReactiveEnt", {"soundalias", "reactive_radius"}},
				{"Exploder", {"fxid", "delay", "flag", "repeat", "delay_min", "delay_max", "exploder", "soundalias", "loopsound"}},
			};

			std::string format_vector(const std::string& value)
			{
				if (!value.starts_with('(') || !value.ends_with(')'))
				{
					return "(0, 0, 0)";
				}

				std::string text;
				for (const auto& component : script_text::split_arguments(value.substr(1, value.size() - 2)))
				{
					text += (text.empty() ? "" : ", ") + component;
				}

				return "(" + text + ")";
			}
		}

		std::vector<effect> read_effects(const std::string& source)
		{
			static const std::regex effect_expr(R"re(level\._effect\s*\[\s*"([^"]+)"\s*\]\s*=\s*loadfx\s*\(\s*"([^"]+)"\s*\)\s*;)re", std::regex::icase);

			std::vector<effect> effects;
			for (auto it = std::sregex_iterator(source.begin(), source.end(), effect_expr); it != std::sregex_iterator(); ++it)
			{
				effects.emplace_back((*it)[1].str(), effect_name((*it)[2].str()));
			}

			return effects;
		}

		void add_global_effects(const common_scripts& common, const find_rawfile_text& find_text, const std::set<std::string>& struct_names,
			std::vector<effect>& effects, script_assets& assets)
		{
			auto source = common.find_source ? common.find_source("maps/mp/_global_fx") : std::string();
			if (source.empty())
			{
				source = script::strip_comments(find_text("maps/mp/_global_fx.gsc"));
			}

			std::set<std::string> added;
			for (const auto& call : script_text::read_calls(source))
			{
				if (call.name != "global_fx" || call.arguments.size() < 3)
				{
					continue;
				}

				const auto target_name = script_text::unquote(call.arguments[0]);
				if (!struct_names.contains(target_name) || !added.insert(target_name).second)
				{
					continue;
				}

				const auto name = effect_name(script_text::unquote(call.arguments[2]));
				const auto is_dumpster = target_name == "me_dumpster_fire_FX_origin";
				effects.emplace_back(is_dumpster ? "fx/fire/firelp_med_pm" : name, name); // iw6 _global_fx id
				if (is_dumpster)
				{
					assets.looping_sounds.insert("fire_dumpster_medium"); // not in the iw6 common lists
				}
			}
		}

		std::string write_effects(const std::vector<effect>& effects)
		{
			std::string text = "main()\n{\n";
			for (const auto& [id, name] : effects)
			{
				text += std::format("\tlevel._effect[ \"{}\" ] = loadfx( \"{}\" );\n", id, name);
			}

			return text + "}\n";
		}

		std::vector<createfx_entity> read_createfx(const std::string& map, const std::string& source)
		{
			static const std::regex create_expr(R"re(^ent\s*=\s*(?:[\w\\]+::)?create(\w+)\s*\(\s*(?:"([^"]*)")?\s*\)\s*;$)re", std::regex::icase);
			static const std::regex value_expr(R"re(^ent\.v\s*\[\s*"(\w+)"\s*\]\s*=\s*([^;]+);$)re");
			static const std::regex transform_expr(R"re(^ent\s+set_origin_and_angles\s*\((.*)\)\s*;$)re");

			std::vector<createfx_entity> entities;
			auto skipped = false;
			for (const auto& statement : script_text::read_main_statements(source))
			{
				std::smatch match;
				if (std::regex_match(statement, match, create_expr))
				{
					const auto name = utils::string::to_lower(match[1].str());
					const auto kind = std::ranges::find_if(createfx_keys, [&](const auto& entry) { return utils::string::to_lower(entry.first) == name; });
					skipped = kind == createfx_keys.end();
					if (skipped)
					{
						ZONETOOL_WARNING("createfx \"%s\": \"create%s\" is not converted", map.data(), match[1].str().data());
						continue;
					}

					entities.push_back({kind->first, match[2].str(), {}});
				}
				else if (skipped || entities.empty())
				{
					continue;
				}
				else if (std::regex_match(statement, match, value_expr))
				{
					entities.back().values.emplace_back(match[1].str(), script_text::trim(match[2].str()));
				}
				else if (std::regex_match(statement, match, transform_expr))
				{
					const auto arguments = script_text::split_arguments(match[1].str());
					if (arguments.size() == 2)
					{
						entities.back().values.emplace_back("origin", arguments[0]);
						entities.back().values.emplace_back("angles", arguments[1]);
					}
				}
			}

			return entities;
		}

		std::string write_createfx(const std::vector<createfx_entity>& entities)
		{
			auto text = std::format("//_createfx generated. Do not touch!!\n#include common_scripts\\utility;\n#include common_scripts\\_createfx;\n\n\n"
				"main()\n{{\n\t// CreateFX fx entities placed: {}\n", entities.size());
			for (const auto& [kind, id, values] : entities)
			{
				text += id.empty() ? std::format("\tent = create{}();\n", kind) : std::format("\tent = create{}( \"{}\" );\n", kind, id);
				text += std::format("\tent set_origin_and_angles( {}, {} );\n", format_vector(script_text::find_value(values, "origin")),
					format_vector(script_text::find_value(values, "angles")));
				for (const auto& key : createfx_keys.at(kind))
				{
					if (const auto value = script_text::find_value(values, key); !value.empty())
					{
						text += std::format("\tent.v[ \"{}\" ] = {};\n", key, value);
					}
				}

				text += "\n";
			}

			return text + "}\n";
		}
	}
}
