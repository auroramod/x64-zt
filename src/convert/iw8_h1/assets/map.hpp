#pragma once
#include "../include.hpp"

namespace zonetool::iw8::converter::h1::map
{
	constexpr std::uint16_t sun_light = 1;
	constexpr std::uint16_t no_light = 2047; // last environment of every stock map

	struct source
	{
		const GfxWorld* gfx_world{};
		const ComWorld* com_world{};
		const clipMap_t* clip_map{};
		const MapEnts* map_ents{};
	};

	void set_name(const std::string& name);
	const std::string& get_name();
	std::string get_bsp_name();
	void dump(const source& map);

	void dump_lights(const source& map);
	void dump_world(const source& map);
	void dump_collision(const source& map);
	void dump_entities(const source& map);
	std::string get_entity_text(const source& map);
}
