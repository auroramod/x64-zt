#include <std_include.hpp>
#include "common_scripts.hpp"
#include "destructibles.hpp"
#include "../script.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			using asset_names = std::set<std::string> script_assets::*;

			const std::unordered_map<std::string, std::vector<std::pair<asset_names, std::size_t>>> asset_arguments =
			{
				{"precachemodel", {{&script_assets::models, 0}}},
				{"setmodel", {{&script_assets::models, 0}}},
				{"destructible_part", {{&script_assets::models, 1}}},
				{"destructible_state", {{&script_assets::models, 1}}},
				{"random_dynamic_attachment", {{&script_assets::models, 1}, {&script_assets::models, 2}}},
				{"loadfx", {{&script_assets::effects, 0}}},
				{"destructible_fx", {{&script_assets::effects, 1}}},
				{"destructible_loopfx", {{&script_assets::effects, 1}}},
				{"playsound", {{&script_assets::sounds, 0}}},
				{"destructible_sound", {{&script_assets::sounds, 0}}},
				{"playloopsound", {{&script_assets::looping_sounds, 0}}},
				{"destructible_loopsound", {{&script_assets::looping_sounds, 0}}},
				{"destructible_anim", {{&script_assets::anims, 5}}},
			};

			const std::unordered_map<std::string, script_assets> object_assets = // common_scripts/_dynamic_world
			{
				{"vending_machine", {{}, {"fx/explosions/tv_explosion"}, {"vending_machine_button_press", "vending_machine_soda_drop"}, {"vending_machine_hum"}, {}}},
				{"interactive_tv", {{"com_tv1", "com_tv1_d", "com_tv1_testpattern", "com_tv2", "com_tv2_d", "com_tv2_testpattern"},
					{"fx/explosions/tv_explosion"}, {"tv_shot_burst"}, {}, {}}},
				{"trigger_multiple_dyn_metal_detector", {{}, {"fx/props/metal_detector_light"}, {"alarm_metal_detector"}, {}, {}}},
				{"trigger_multiple_dyn_motion_light", {{"com_two_light_fixture_off", "com_two_light_fixture_on"}, {}, {"switch_auto_lights_off", "switch_auto_lights_on"}, {}, {}}},
				{"trigger_multiple_dyn_photo_copier", {{}, {}, {"mach_copier_run"}, {}, {}}},
				{"trigger_multiple_dyn_copier_no_light", {{}, {}, {"mach_copier_run"}, {}, {}}},
				{"radiation", {{}, {}, {}, {"item_geigercouner_level2", "item_geigercouner_level3", "item_geigercouner_level4"}, {}}}, // maps/mp/_radiation
			};

			std::string add_effect_prefixes(const std::string& source)
			{
				static const std::string call = R"re((\b(?:loadfx\s*\(|destructible_(?:loop)?fx\s*\([^,;]*,)\s*))re";
				static const std::regex literal_expr(call + R"re("(?!v?fx/))re", std::regex::icase);
				static const std::regex variable_expr(call + R"re((?!undefined\b)([a-z_]\w*))re", std::regex::icase);

				const auto result = std::regex_replace(source, literal_expr, "$1\"fx/");
				return std::regex_replace(result, variable_expr, "$1\"fx/\" + $2");
			}

			std::string convert_includes(const std::string& source, const common_scripts& common)
			{
				static const std::regex include_expr(R"re(#include\s+([\w\\]+)\s*;)re", std::regex::icase);
				static const std::regex name_expr(R"re("[^"]*"|[\w\\]+\s*::\s*\w+|::\s*(\w+)|\b(\w+)(?=\s*\())re");

				const auto functions = script_text::read_functions(source);
				std::unordered_map<std::string, std::string> paths;
				for (auto it = std::sregex_iterator(source.begin(), source.end(), include_expr); it != std::sregex_iterator(); ++it)
				{
					const auto path = (*it)[1].str();
					auto file = path;
					std::ranges::replace(file, '\\', '/');
					for (const auto& [name, function] : script_text::read_functions(common.find_source(file)))
					{
						if (!functions.contains(name))
						{
							paths.try_emplace(name, path);
						}
					}
				}

				std::string result;
				auto start = source.begin();
				for (auto it = std::sregex_iterator(source.begin(), source.end(), name_expr); it != std::sregex_iterator(); ++it)
				{
					const auto name = (*it)[1].str() + (*it)[2].str();
					const auto path = paths.find(utils::string::to_lower(name));
					result.append(start, (*it)[0].first);
					result += path == paths.end() ? it->str() : path->second + "::" + name;
					start = (*it)[0].second;
				}

				return std::regex_replace(result.append(start, source.end()), include_expr, "");
			}

			std::string add_function(const std::string& source, const std::string& script, const std::string& name, const common_scripts& common)
			{
				const std::regex call_expr("(\\w+(\\\\\\w+)+\\s*::\\s*)?\\b" + name + "(?=\\s*\\()", std::regex::icase);

				if (!std::regex_search(source, call_expr) || script_text::read_functions(source).contains(name))
				{
					return source;
				}

				const auto functions = script_text::read_functions(common.find_source(script));
				const auto function = functions.find(name);
				return function == functions.end() ? source : std::regex_replace(source, call_expr, name) + "\n" + script_text::write_function(name, function->second);
			}

			std::string add_vector_multiply(const std::string& source, const common_scripts& common)
			{
				return add_function(source, "common_scripts/utility", "vector_multiply", common); // not in the iw6 utility script
			}

			std::string rename_engine_names(const std::string& source)
			{
				auto result = source;
				for (const auto& [name, function] : script_text::read_functions(source))
				{
					if (script::is_engine_function(name))
					{
						result = std::regex_replace(result, std::regex("\\b" + name + "(?=\\s*\\()", std::regex::icase), "script_" + name);
					}
				}

				return result;
			}

			void collect_call_assets(const std::vector<script_text::call>& calls, script_assets& assets)
			{
				for (const auto& call : calls)
				{
					const auto entry = asset_arguments.find(call.name);
					if (entry == asset_arguments.end())
					{
						continue;
					}

					for (const auto& [names, index] : entry->second)
					{
						const auto argument = index < call.arguments.size() ? call.arguments[index] : std::string();
						const auto name = utils::string::to_lower(script_text::unquote(argument));
						if (name.empty() || name.size() == argument.size() || name.contains('"'))
						{
							continue;
						}

						(assets.*names).insert(names == &script_assets::effects ? effect_name(name) : name);
						if (call.name == "random_dynamic_attachment")
						{
							assets.models.insert(name + "_destroy");
						}
					}
				}
			}

			void collect_assigned_sounds(const std::string& source, const common_scripts& common, script_assets& assets)
			{
				static const std::regex assign_expr(R"re([^=!<>]=\s*"([^"]+)"\s*;)re");

				for (auto it = std::sregex_iterator(source.begin(), source.end(), assign_expr); it != std::sregex_iterator(); ++it)
				{
					const auto name = utils::string::to_lower((*it)[1].str());
					if (const auto looping = common.is_looping_sound(name))
					{
						(*looping ? assets.looping_sounds : assets.sounds).insert(name);
					}
				}
			}

			bool dump_script(const std::string& name, const std::string& source, const common_scripts& common, script_assets& assets)
			{
				try
				{
					script::dump(name, source);
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("script \"%s\" is not converted: %s", name.data(), e.what());
					return false;
				}

				collect_source_assets(source, common, assets);
				return true;
			}

			bool dump_common_script(const std::string& name, const std::string& source, const common_scripts& common, script_assets& assets)
			{
				return dump_script(name, convert_source(source, common), common, assets);
			}
		}

		std::string effect_name(const std::string& name)
		{
			return name.starts_with("fx/") ? name : "fx/" + name; // Scr_LoadFX (0x1403B2F60)
		}

		std::string convert_source(const std::string& source, const common_scripts& common)
		{
			static const std::regex weapon_expr(R"re(\bprecacheitem\s*\([^()]*\)\s*;)re", std::regex::icase);

			return add_effect_prefixes(add_vector_multiply(std::regex_replace(source, weapon_expr, ""), common)); // unknown item is a script error (0x1403BDB10)
		}

		void collect_source_assets(const std::string& source, const common_scripts& common, script_assets& assets)
		{
			collect_call_assets(script_text::read_calls(source), assets);
			collect_assigned_sounds(source, common, assets);
		}

		void collect_object_assets(const std::set<std::string>& objects, const common_scripts& common, script_assets& assets)
		{
			const auto is_loaded = [&](const std::string& sound) { return common.is_looping_sound(sound).has_value(); };
			for (const auto& [object, used] : object_assets)
			{
				if (!objects.contains(object))
				{
					continue;
				}

				assets.models.insert(used.models.begin(), used.models.end());
				assets.effects.insert(used.effects.begin(), used.effects.end());
				std::ranges::copy_if(used.sounds, std::inserter(assets.sounds, assets.sounds.end()), is_loaded);
				std::ranges::copy_if(used.looping_sounds, std::inserter(assets.looping_sounds, assets.looping_sounds.end()), is_loaded);
			}
		}

		bool dump_barrels(const std::string& source, const common_scripts& common, script_assets& assets)
		{
			static const std::regex noteworthy_expr(R"re(\w+\s*=\s*getentarray\s*\([^()]*"script_noteworthy"\s*\)\s*;)re", std::regex::icase);

			const auto result = std::regex_replace(convert_includes(source, common), noteworthy_expr, ""); // not an entity field (0x1408747E0)
			return !source.empty() && dump_common_script("maps/mp/_explosive_barrels", result, common, assets);
		}

		bool dump_pipes(const common_scripts& common, script_assets& assets)
		{
			const auto source = convert_includes(common.find_source("common_scripts/_pipes"), common);
			return !source.empty() && dump_common_script("common_scripts/_pipes", source, common, assets);
		}

		void dump_destructible_script(const common_scripts& common, script_assets& assets)
		{
			static const std::regex type_expr(R"re(\bcommon_scripts\\_destructible_types\s*::\s*maketype\b)re", std::regex::icase);
			static const std::regex effect_expr(R"re((?:\bcommon_scripts\\utility\s*::\s*|\b)_loadfx(?=\s*\())re", std::regex::icase); // not in the h1 utility script

			const auto types = script_text::read_functions(common.find_source("common_scripts/_destructible_types"));
			const auto index_function = types.find("getinfoindex");
			auto source = convert_includes(common.find_source("common_scripts/_destructible"), common);
			if (source.empty() || index_function == types.end())
			{
				ZONETOOL_WARNING("common_scripts/_destructible is not loaded, destructibles are static");
				return;
			}

			source = std::regex_replace(std::regex_replace(source, type_expr, "get_type"), effect_expr, "loadfx");
			source = add_function(source, "maps/mp/_utility", "array_levelthread", common); // not in the h1 mp utility script
			source = rename_engine_names(add_vector_multiply(source, common));
			source += "\n" + script_text::write_function("getinfoindex", index_function->second);
			source += R"(
get_type( type )
{
	index = getinfoindex( type );
	if ( index < 0 && isdefined( level.destructible_functions[type] ) )
	{
		[[ level.destructible_functions[type] ]]();
		index = getinfoindex( type );
	}

	return index;
}
)";
			dump_script("common_scripts/_destructible", source, common, assets);
		}

		std::set<std::string> dump_destructibles(const std::set<std::string>& types, const common_scripts& common, script_assets& assets)
		{
			const auto source = !types.empty() ? common.find_source("common_scripts/_destructible_types") : std::string();
			const auto functions = script_text::read_functions(convert_includes(source, common));

			std::set<std::string> converted;
			for (const auto& type : types)
			{
				const auto converted_type = destructibles::convert(functions, type);
				if (converted_type && dump_common_script("destructible_scripts/" + utils::string::to_lower(type), converted_type->source, common, assets))
				{
					collect_call_assets(converted_type->calls, assets);
					converted.insert(type);
				}
			}

			return converted;
		}
	}
}
