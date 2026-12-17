#include <std_include.hpp>
#include "../include.hpp"
#include "rawfile.hpp"

#include <utils/string.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace rawfile
	{
		namespace
		{
			std::string art_source;
			std::string fog_source;
			std::unordered_set<std::string> dumped_visions;

			const std::unordered_set<std::string> h1_vision_dvars =
			{
				"r_glow",
				"r_glowRadius0",
				"r_glowBloomPinch",
				"r_glowBloomCutoff",
				"r_glowBloomDesaturation",
				"r_glowBloomIntensity0",
				"r_glowUseAltCutoff",
				"r_filmEnable",
				"r_filmContrast",
				"r_filmBrightness",
				"r_filmDesaturation",
				"r_filmDesaturationDark",
				"r_filmInvert",
				"r_filmLightTint",
				"r_filmMediumTint",
				"r_filmDarkTint",
				"r_primaryLightUseTweaks",
				"r_primaryLightTweakDiffuseStrength",
				"r_primaryLightTweakSpecularStrength",
				"r_charLightAmbient",
				"r_viewModelPrimaryLightUseTweaks",
				"r_viewModelPrimaryLightTweakDiffuseStrength",
				"r_viewModelPrimaryLightTweakSpecularStrength",
				"r_viewModelLightAmbient",
			};

			void write_text(const std::string& name, const std::string& text)
			{
				filesystem::file file(name);
				file.open("wb");
				file.write(text);
				file.close();
			}

			std::string trim(const std::string& value)
			{
				const auto start = value.find_first_not_of(" \t\r\n");
				if (start == std::string::npos)
				{
					return {};
				}

				return value.substr(start, value.find_last_not_of(" \t\r\n") - start + 1);
			}

			std::string convert_vision(const std::string& name, const std::string& source)
			{
				static const std::regex line_regex(R"re(^\s*(\w+)\s+"([^"]*)")re");

				std::string text;
				std::vector<std::string> dropped;
				for (const auto& line : utils::string::split(source, '\n'))
				{
					std::smatch match;
					if (!std::regex_search(line, match, line_regex))
					{
						continue;
					}

					if (!h1_vision_dvars.contains(match[1].str()))
					{
						dropped.emplace_back(match[1].str());
						continue;
					}

					text += std::format("{} \"{}\"\n", match[1].str(), match[2].str());
				}

				if (!dropped.empty())
				{
					ZONETOOL_WARNING("vision \"%s\": %zu dvars have no H1 vision dvar (%s)", name.data(), dropped.size(), dropped.front().data());
				}

				return text;
			}

			std::vector<fog_set> read_fog_sets(const std::string& source)
			{
				static const std::regex name_regex(R"re(create_vision_set_fog\(\s*"([^"]*)")re");
				static const std::regex value_regex(R"re(^\s*ent\.(\w+)\s*=\s*(.+?);)re");

				std::vector<fog_set> sets;
				for (const auto& line : utils::string::split(source, '\n'))
				{
					std::smatch match;
					if (std::regex_search(line, match, name_regex))
					{
						sets.push_back({match[1].str(), {}});
					}
					else if (!sets.empty() && std::regex_search(line, match, value_regex))
					{
						sets.back().values.emplace_back(match[1].str(), match[2].str());
					}
				}

				return sets;
			}

			std::optional<fog_set> read_exp_fog(const std::string& source, const std::string& vision)
			{
				static const std::regex exp_fog_regex(R"re(^\s*setexpfog\s*\(([^;]*)\)\s*;)re", std::regex::icase);
				static const std::array<const char*, 7> keys = {"startDist", "halfwayDist", "red", "green", "blue", "maxOpacity", "transitionTime"};

				for (const auto& line : utils::string::split(source, '\n'))
				{
					std::smatch match;
					if (!std::regex_search(line, match, exp_fog_regex))
					{
						continue;
					}

					const auto args = utils::string::split(match[1].str(), ',');
					if (args.size() < keys.size())
					{
						ZONETOOL_WARNING("setExpFog with %zu arguments is not converted", args.size());
						return {};
					}

					if (args.size() > keys.size())
					{
						ZONETOOL_WARNING("setExpFog sun fog arguments are not converted");
					}

					fog_set set{vision, {}};
					for (auto i = 0u; i < keys.size(); i++)
					{
						set.values.emplace_back(keys[i], trim(args[i]));
					}

					set.values.emplace_back("sunFogEnabled", "0");
					return set;
				}

				return {};
			}

			std::string read_vision_name(const std::string& source, const std::string& map)
			{
				static const std::regex vision_regex(R"re(visionsetnaked\s*\(\s*"([^"]+)")re", std::regex::icase);

				std::smatch match;
				return std::regex_search(source, match, vision_regex) ? match[1].str() : map;
			}

			float intensity_to_ev(const float intensity)
			{
				return 2.84f + std::log2(1000.0f * intensity);
			}

			std::string write_fog_script(const std::vector<fog_set>& sets, const bool hdr)
			{
				std::string text = "main()\n{\n";
				for (const auto& set : sets)
				{
					text += std::format("\tent = maps\\mp\\_art::create_vision_set_fog( \"{}\" );\n", set.name);
					for (const auto& [key, value] : set.values)
					{
						text += std::format("\tent.{} = {};\n", key, value);
						if (hdr && key == "blue")
						{
							text += std::format("\tent.HDRColorIntensity = {:g};\n", intensity_to_ev(1.0f));
						}
						else if (hdr && key == "sunBlue")
						{
							text += std::format("\tent.HDRSunColorIntensity = {:g};\n", intensity_to_ev(1.0f));
						}
					}

					text += "\n";
				}

				return text + "}\n\nsetupfog()\n{\n\tsetDevDvar( \"scr_fog_disable\", \"0\" );\n}\n";
			}

			std::string write_art_script(const std::string& map, const std::string& vision, const bool has_fog)
			{
				std::string text = "main()\n{\n\tlevel.tweakfile = 1;\n";
				if (has_fog)
				{
					text += std::format("\tmaps\\createart\\{}_fog_hdr::setupfog();\n", map);
				}

				return text + std::format("\tvisionsetnaked( \"{}\", 0 );\n}}\n", vision);
			}
		}

		void dump(const std::string& name, const std::string& text)
		{
			const auto& map = filesystem::get_fastfile();
			if (name == std::format("maps/createart/{}_art.gsc", map))
			{
				art_source = text;
			}
			else if (name == std::format("maps/createart/{}_fog.gsc", map))
			{
				fog_source = text;
			}
			else if (name.starts_with("vision/") && name.ends_with(".vision"))
			{
				write_text(name, convert_vision(name, text));
				dumped_visions.insert(name);
			}
			else
			{
				write_text(name, text);
			}
		}

		void finish(const find_rawfile_text& find_text)
		{
			const auto _ = gsl::finally([]
			{
				art_source.clear();
				fog_source.clear();
				dumped_visions.clear();
			});

			if (art_source.empty() && fog_source.empty())
			{
				return;
			}

			const auto& map = filesystem::get_fastfile();
			const auto vision = read_vision_name(art_source, map);

			auto sets = read_fog_sets(fog_source);
			if (sets.empty())
			{
				if (const auto exp_fog = read_exp_fog(art_source, vision))
				{
					sets.emplace_back(*exp_fog);
				}
			}

			const auto vision_name = std::format("vision/{}.vision", vision);
			if (!dumped_visions.contains(vision_name))
			{
				if (const auto source = find_text(vision_name); !source.empty())
				{
					write_text(vision_name, convert_vision(vision_name, source));
				}
				else
				{
					ZONETOOL_WARNING("vision \"%s\" is not loaded", vision_name.data());
				}
			}

			if (sets.empty())
			{
				ZONETOOL_WARNING("map \"%s\" has no fog", map.data());
			}
			else
			{
				write_text(std::format("maps/createart/{}_fog.gsc", map), write_fog_script(sets, false));
				write_text(std::format("maps/createart/{}_fog_hdr.gsc", map), write_fog_script(sets, true));
			}

			write_text(std::format("maps/createart/{}_art.gsc", map), write_art_script(map, vision, !sets.empty()));
		}

		void dump_destructible_scripts(const find_rawfile_text& find_text)
		{
			static const std::regex loadfx_regex(R"re((^|[^\w:\\])_loadfx\s*\()re");

			for (const auto* name : {"common_scripts/_destructible.gsc", "common_scripts/_destructible_types.gsc"})
			{
				const auto text = find_text(name);
				if (text.empty())
				{
					ZONETOOL_WARNING("destructible script \"%s\" is not loaded, destructibles do not work", name);
					continue;
				}

				write_text(name, std::regex_replace(text, loadfx_regex, "$1loadfx("));
			}
		}
	}
}
