#pragma once
#include "statebits.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		struct slot_source
		{
			std::uint32_t source;
			std::uint32_t fog_source;
			std::vector<std::uint32_t> targets;
			const char* suffix;
			light_type light;
		};

		struct technique_recipe
		{
			std::string suffix;
			std::uint32_t source;
			std::vector<std::pair<light_type, std::uint32_t>> lights; // iw5 slots
			bool is_dynamic;
			std::vector<std::uint32_t> targets;
		};

		struct light_combination
		{
			std::uint32_t target;
			light_type first;
			light_type second;
		};

		std::string dump(Material* material, const std::string& material_name); // returns the iw6 name
	}
}
