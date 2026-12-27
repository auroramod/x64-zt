#pragma once
#include "settings.hpp"

namespace zonetool::cli
{
	struct map_route
	{
		const game* stage;
		const game* target;
		const converter* to_stage;
		const converter* to_target;
	};

	std::optional<map_route> find_map_route(std::string_view source, std::string_view target);
	void dump_map(const settings& settings, const map_route& route, const std::string& map, const std::filesystem::path& zone_path);
}
