#pragma once
#include "../../include.hpp"

namespace zonetool::iw6::converter::h1::gfxworld
{
	void convert_light_grid_tree(const GfxWorld* asset, zonetool::h1::GfxLightGridTree& tree, utils::memory::allocator& allocator);
}
