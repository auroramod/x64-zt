#include <std_include.hpp>
#include "../include.hpp"
#include "aipaths.hpp"

#include <iw6/assets/aipaths.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace aipaths
	{
		void dump_empty(const std::string& map)
		{
			const auto name = std::format("maps/mp/{}.d3dbsp", map);

			zonetool::iw6::PathData asset{};
			asset.name = name.data();
			asset.version = 21;
			zonetool::iw6::path_data::dump(&asset);
		}
	}
}
