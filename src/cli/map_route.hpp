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

	struct chain_hop
	{
		const game* source;
		const game* target;
		const converter* conv;
	};

	struct chain_route
	{
		std::vector<chain_hop> hops;
	};

	std::optional<map_route> find_map_route(std::string_view source, std::string_view target);
	void dump_map(const settings& settings, const map_route& route, const std::string& map, const std::filesystem::path& zone_path);

	std::optional<chain_route> find_chain_route(std::string_view source, std::string_view target);
	void dump_chain(const settings& settings, const chain_route& route, const std::string& zone_name, const std::filesystem::path& zone_path);
}
