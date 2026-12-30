#pragma once

#include "../mapents.hpp"

namespace zonetool::t7::converter::h1::mapents
{
	constexpr auto scene_name = "t7_scene";
	constexpr auto moving_scene_name = "t7_scene_moving";
	constexpr auto scripted_scene_key = "scripted_scene"; // written by the converter, how it starts
	constexpr auto unplaced_scene = "unplaced"; // a script of BO3 gives it a place
	constexpr auto out_of_bounds_name = "OutOfBounds";
	constexpr auto water_name = "t7_water";
	constexpr auto waterfall_name = "waterfall";
	constexpr auto undertow_name = "t7_undertow";

	struct mode_spawns
	{
		const char* spawn;
		const char* allies_start;
		const char* axis_start;
	};

	std::array<float, 3> read_vector(const std::string* text);
	std::vector<std::array<float, 3>> find_spawns(const map_source& source); // of each game mode
	std::string write_vector(const float* values);

	std::vector<entity> convert_entities(const map_source& source, const target::MapTriggers& triggers);
	std::vector<target::SpawnPointEntityRecord> convert_spawns(const map_source& source);
}
