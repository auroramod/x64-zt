#include <std_include.hpp>
#include "fog.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			std::string evaluate_quotient(const std::string& value)
			{
				const auto divide = value.find('/');
				return divide == std::string::npos ? value : std::format("{:g}", std::atof(value.data()) / std::atof(value.data() + divide + 1));
			}
		}

		std::vector<fog_set> read_fog_sets(const std::string& source)
		{
			static const std::regex fog_expr(R"re(create_vision_set_fog\s*\(\s*"([^"]*)"|\bent\.(\w+)\s*=\s*([^;]+);)re", std::regex::icase);

			std::vector<fog_set> sets;
			for (auto it = std::sregex_iterator(source.begin(), source.end(), fog_expr); it != std::sregex_iterator(); ++it)
			{
				if ((*it)[1].matched)
				{
					sets.push_back({(*it)[1].str(), {}});
				}
				else if (!sets.empty())
				{
					sets.back().values.emplace_back((*it)[2].str(), script_text::trim((*it)[3].str()));
				}
			}

			return sets;
		}

		std::optional<fog_set> read_exp_fog(const std::string& map, const std::string& source)
		{
			static const std::regex exp_fog_expr(R"re(\bsetexpfog\s*\(([^;]*)\)\s*;)re", std::regex::icase);
			static const std::vector<std::string> iw3_keys = {"startDist", "halfwayDist", "red", "green", "blue", "transitionTime"};
			static const std::vector<std::string> iw4_keys = {"startDist", "halfwayDist", "red", "green", "blue", "maxOpacity", "transitionTime"};
			static const std::vector<std::string> sun_keys = {"startDist", "halfwayDist", "red", "green", "blue", "maxOpacity", "transitionTime",
				"sunRed", "sunGreen", "sunBlue", "sunDir", "sunBeginFadeAngle", "sunEndFadeAngle", "normalFogScale"};

			std::smatch match;
			if (!std::regex_search(source, match, exp_fog_expr))
			{
				return {};
			}

			const auto arguments = script_text::split_arguments(match[1].str());
			const auto* keys = arguments.size() == iw3_keys.size() ? &iw3_keys : arguments.size() == iw4_keys.size() ? &iw4_keys
				: arguments.size() == sun_keys.size() ? &sun_keys : nullptr;
			if (!keys)
			{
				ZONETOOL_WARNING("map \"%s\": setExpFog with %zu arguments is not converted", map.data(), arguments.size());
				return {};
			}

			fog_set set{map, {}};
			for (auto i = 0u; i < keys->size(); i++)
			{
				set.values.emplace_back(keys->at(i), evaluate_quotient(arguments[i]));
			}

			if (keys == &iw3_keys)
			{
				set.values.emplace_back("maxOpacity", "1");
			}

			set.values.emplace_back("sunFogEnabled", keys == &sun_keys ? "1" : "0");
			return set;
		}

		std::string write_fog(const std::vector<fog_set>& sets)
		{
			std::string text = "// _createart generated.  modify at your own risk. \nmain()\n{\n";
			for (const auto& [name, values] : sets)
			{
				text += std::format("\tent = maps\\mp\\_art::create_vision_set_fog( \"{}\" );\n", name);
				for (const auto& [key, value] : values)
				{
					text += std::format("\tent.{} = {};\n", key, value);
				}

				text += "\tent.HDRColorIntensity = 1;\n\tent.HDRSunColorIntensity = 1;\n\n";
			}

			return text + "}\n";
		}
	}
}
