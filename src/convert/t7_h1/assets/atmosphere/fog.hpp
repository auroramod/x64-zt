#pragma once

#include "../../include.hpp"

namespace zonetool::t7::converter::h1::atmosphere::fog
{
	using vec3 = std::array<float, 3>;

	struct fog_model // transmission = 1 - extinction * (1 - 2^-(absorption * depth))
	{
		vec3 radiance; // of thick fog
		vec3 haze_radiance;
		float haze_anisotropy;
		vec3 absorption;
		float extinction;
		float distance_scale; // depth = (distance * distance_scale - start) / half_distance
		float start;
		float half_distance;
		float base_height;
		float half_height;
		float sun_strength;
		vec3 sun_direction;
		float sky_distance;

		bool operator==(const fog_model&) const = default;
	};

	struct fog_volume
	{
		std::string vision;
		std::vector<std::array<float, 4>> planes; // face outwards, none for the whole map
		float blend_time;
	};

	std::vector<fog_volume> get_volumes(const map_source& source); // the first one around the camera wins

	std::string make_script(const map_source& source); // maps/createart/<map>_fog_hdr.gsc
	bool is_in_sky(const map_source& source); // the sky image holds the fog
}
