#pragma once

namespace zonetool::iw7::converter::iw8::loadscreen
{
	bool is_map(const std::string& zone_name);
	void dump_image(const std::string& source_map);
	void dump_zone(const std::string& source_map);
}
