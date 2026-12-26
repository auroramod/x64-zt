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

			std::string add_effect_prefixes(const std::string& source)
			{
				static const std::string call = R"re((\b(?:loadfx\s*\(|destructible_(?:loop)?fx\s*\([^,;]*,)\s*))re";
				static const std::regex literal_expr(call + R"re("(?!v?fx/))re", std::regex::icase);
				static const std::regex variable_expr(call + R"re((?!undefined\b)([a-z_]\w*))re", std::regex::icase);

				const auto result = std::regex_replace(source, literal_expr, "$1\"fx/");
				return std::regex_replace(result, variable_expr, "$1\"fx/\" + $2");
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

			bool dump_common_script(const std::string& name, const std::string& source, const common_scripts& common, script_assets& assets)
			{
				static const std::regex weapon_expr(R"re(\bprecacheitem\s*\([^()]*\)\s*;)re", std::regex::icase);

				try
				{
					script::dump(name, add_effect_prefixes(std::regex_replace(source, weapon_expr, ""))); // unknown item is a script error (0x1403BDB10)
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("script \"%s\" is not converted: %s", name.data(), e.what());
					return false;
				}

				collect_call_assets(script_text::read_calls(source), assets);
				collect_assigned_sounds(source, common, assets);
				return true;
			}
		}

		std::string effect_name(const std::string& name)
		{
			return name.starts_with("fx/") ? name : "fx/" + name; // Scr_LoadFX (0x1403B2F60)
		}

		bool dump_barrels(const std::string& source, const common_scripts& common, script_assets& assets)
		{
			return common.find_source && !source.empty() && dump_common_script("maps/mp/_explosive_barrels", source, common, assets);
		}

		bool dump_pipes(const common_scripts& common, script_assets& assets)
		{
			const auto source = common.find_source ? common.find_source("common_scripts/_pipes") : std::string();
			return !source.empty() && dump_common_script("common_scripts/_pipes", source, common, assets);
		}

		std::set<std::string> dump_destructibles(const std::set<std::string>& types, const common_scripts& common, script_assets& assets)
		{
			const auto source = !types.empty() && common.find_source ? common.find_source("common_scripts/_destructible_types") : std::string();
			const auto functions = script_text::read_functions(source);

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
