#pragma once

namespace zonetool::jup::converter::t10::keyvaluepairs
{
	void dump(KeyValuePairs* asset);
	std::string dump_language_zone(const std::string& prefix, const std::string& map_name);
}
