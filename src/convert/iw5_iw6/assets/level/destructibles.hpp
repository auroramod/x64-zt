#pragma once
#include "script_text.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace destructibles
	{
		struct converted_type
		{
			std::string source;
			std::vector<script_text::call> calls;
		};

		std::optional<converted_type> convert(const script_text::function_map& functions, const std::string& type);
	}
}
