#pragma once

#include "translate.hpp"

namespace zonetool::t7::converter::h1::scripts::map_events
{
	using vec3 = std::array<float, 3>;

	struct script_model
	{
		std::string name;
		vec3 origin;
		vec3 angles;
		float scale{1.0f};
	};

	struct script_trigger
	{
		vec3 origin;
		float radius;
		float height;
	};

	struct trigger_sound
	{
		std::string targetname;
		std::string alias;
		float wait;
	};

	struct timed_scene
	{
		std::string bundle;
		std::string place; // the targetname of a script_struct
		float time;
	};

	struct timed_sound
	{
		std::string alias;
		vec3 origin;
		float time;
	};

	struct moved_spawn
	{
		std::string targetname;
		vec3 from;
		vec3 to;
		vec3 angles;
	};

	struct events // what the BO3 scripts of the map do with fixed values
	{
		std::vector<script_model> models;
		std::vector<script_model> clips; // spawncollision
		std::vector<script_trigger> kill_triggers;
		std::vector<script_trigger> out_of_bounds;
		std::vector<trigger_sound> sounds;
		std::set<std::string> exploders;
		std::vector<timed_scene> scenes;
		std::vector<timed_sound> timed_sounds;
		std::vector<moved_spawn> moved_spawns;
		std::string compass_range;
	};

	const events& get(const map_source& source); // read once
	bool starts_scenes(const map_source& source);
	const translate::translator& translated(const map_source& source);
	void report(const map_source& source); // warns about each event without a conversion
	void clear();
}
