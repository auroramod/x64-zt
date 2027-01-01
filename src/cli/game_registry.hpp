#pragma once

#include <game.hpp>

namespace zonetool::cli
{
	std::span<const game* const> enabled_games();
	std::span<const converter* const> enabled_converters();
	const game* find_game(std::string_view name);
	const converter* find_converter(std::string_view source, std::string_view target);
}
