#pragma once
#include "../../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		std::string read_vision_name(const std::string& map, const std::string& source);
		std::string convert_vision(const std::string& source);
		void dump_neutral_tone(const std::string& map);
	}
}
