#pragma once

#include "../gfxworld.hpp"

namespace zonetool::t7::converter::h1::gfxworld::glass_shadows
{
	using point = std::array<float, 3>;

	void add_surfaces(world_build& build);
	bool is_blocked(const map_source& source, const point& from, const point& direction);
}
