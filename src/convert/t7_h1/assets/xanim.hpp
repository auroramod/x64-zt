#pragma once

#include "../include.hpp"

#include <t7_iw7/map_common.hpp>

namespace zonetool::t7::converter::h1::xanim
{
	bool loops(const iw7::map::scene_spawn& spawn); // a scene that a script starts plays once
	std::string use(const XAnimParts* asset, bool loop = false); // the first use decides the loop
	void clear();
}
