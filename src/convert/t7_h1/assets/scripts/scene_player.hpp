#pragma once

#include "../../include.hpp"

#include <t7_iw7/map_common.hpp>

namespace zonetool::t7::converter::h1::scripts::scene_player
{
	enum class start
	{
		waits,
		shown,
		plays,
	};

	struct scene_object
	{
		std::string name;
		std::string align; // the name of an object or of a place in the map
		const XModel* model;
		XAnimParts* main;
		XAnimParts* init;
		XAnimParts* init_loop;
		XAnimParts* end;
		XAnimParts* end_loop;
		float main_delay[2];
		float init_delay[2];
		bool first_frame;
		bool spawns_early;
		bool takes_damage;
		bool deletes_at_end;
		std::string damage; // that starts the scene
	};

	struct scene
	{
		std::vector<scene_object> objects;
		std::string next;
		bool next_waits;
		bool loops;
	};

	scene read(const std::string& bundle);
	std::vector<std::string> bundles(const map_source& source, const std::function<bool(const std::string&)>& matches);
	bool is_needed(const scene& scene, start start); // more than one animation from the start
	std::vector<iw7::map::scene_spawn> spawns(const iw7::map_entities::entity& ent); // each model with each of its animations
	std::string make(const map_source& source); // the lines of main
	std::string functions();
}
