#include <std_include.hpp>

#include "script_assets.hpp"

#include <utils/string.hpp>

namespace zonetool
{
	namespace
	{
		std::vector<std::string> get_matches(const std::string& script, const std::regex& pattern)
		{
			std::vector<std::string> names;
			for (std::sregex_iterator match(script.begin(), script.end(), pattern), end; match != end; ++match)
			{
				names.emplace_back(utils::string::to_lower((*match)[1].str()));
			}
			return names;
		}
	}

	std::vector<std::string> get_script_effects(const std::string& script)
	{
		static const std::regex pattern(R"re(loadfx\s*\(\s*"([^"]+)"\s*\))re", std::regex_constants::icase);
		return get_matches(script, pattern);
	}

	std::vector<std::string> get_script_sounds(const std::string& script)
	{
		static const std::regex pattern(R"re((?:ambientplay\s*\(|"soundalias"\s*\]\s*=)\s*"([^"]+)")re", std::regex_constants::icase);
		return get_matches(script, pattern);
	}
}
