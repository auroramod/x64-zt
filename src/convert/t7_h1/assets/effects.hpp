#pragma once

#include "../include.hpp"

namespace zonetool::t7::converter::h1::effects
{
	struct effect_variant // BO3 picks the elements while it plays, H1 has one effect for each case
	{
		bool underwater{};
		bool friendly{}; // seen by the team of the effect
		int size_percent{100};
		int light_step{}; // places where the ratio of BO3 light to H1 light is 2^n of the mean

		auto operator<=>(const effect_variant&) const = default;
	};

	std::string use(const FxEffectDef* asset, const effect_variant& variant = {}); // "" when it is not loaded
	std::string use(const char* name, const effect_variant& variant = {});
	std::string add(const FxEffectDef* asset); // one that no zone has, dumps it at once

	struct effect_loop
	{
		std::string sound; // "" when there is none
		float seconds; // 0 when it does not end
	};

	struct steady_light
	{
		std::array<float, 3> origin;
		std::array<float, 3> color; // H1 units, up to full_distance
		float radius;
		float full_distance;
		float fade; // share of the radius
	};

	const std::vector<steady_light>& find_baked_lights(const map_source& source); // none when H1 draws all of them
	effect_loop use_loop(const FxEffectDef* asset); // for the entity that carries the effect
	void dump(const map_source& source); // the createfx scripts and the effects used so far
	void finish(); // the effects used after dump()
	void clear();
}
