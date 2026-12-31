#include <std_include.hpp>
#include "vision.hpp"

#include <iw6/assets/tonemapping.hpp>

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			const std::unordered_set<std::string> next_gen_keys =
			{
				"r_primaryLightUseTweaks",
				"r_primaryLightTweakDiffuseStrength",
				"r_primaryLightTweakSpecularStrength",
				"r_charLightAmbient",
				"r_viewModelPrimaryLightUseTweaks",
				"r_viewModelPrimaryLightTweakDiffuseStrength",
				"r_viewModelPrimaryLightTweakSpecularStrength",
				"r_viewModelLightAmbient",
			};
		}

		std::string read_vision_name(const std::string& map, const std::string& source)
		{
			static const std::regex vision_expr(R"re(visionsetnaked\s*\(\s*"([^"]+)")re", std::regex::icase);

			std::smatch match;
			return std::regex_search(source, match, vision_expr) ? match[1].str() : map;
		}

		std::string convert_vision(const std::string& source)
		{
			static const std::regex value_expr(R"re(^\s*(\w+)\s+"([^"]*)")re");

			std::string text;
			for (const auto& line : utils::string::split(source, '\n'))
			{
				std::smatch match;
				if (!std::regex_search(line, match, value_expr))
				{
					continue;
				}

				text += std::format("{} \"{}\"\n", match[1].str(), match[2].str());
				if (next_gen_keys.contains(match[1].str()))
				{
					text += std::format("{}_NG \"{}\"\n", match[1].str(), match[2].str());
				}
			}

			return text +
				"r_unlitSurfaceHDRScalar \"1\"\n"
				"r_litSurfaceHDRScalar \"1\"\n"
				"r_hdrSkyIntensity \"1\"\n"
				"r_hdrSkyColorTint \"1 1 1\"\n"; // colorizationSet or toneMapping turns r_film off (0x1402A1C40)
		}

		void dump_neutral_tone(const std::string& map)
		{
			const auto name = std::format("{}_tone", map);

			zonetool::iw6::ToneMapping tone{};
			tone.name = name.data();
			for (auto i = 0; i < 3; i++)
			{
				tone.toeStrength[i] = 1.0f;
				tone.toeAngleDenominator[i] = 1.0f;
				tone.linearStrength[i] = 0.001f;
				tone.linearAngle[i] = 1.0f;
				tone.whitePoint[i] = 1.0f;
				tone.exposure[i] = 1.0f;
			}

			zonetool::iw6::tonemapping::dump(&tone);
		}
	}
}
