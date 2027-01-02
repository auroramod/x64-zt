#pragma once

#include "terrain_decals.hpp"

namespace zonetool::jup::converter::t10::terrain_spline
{
	std::vector<std::vector<terrain_decals::corner>> make_strip(const GfxWorldStaticModels& smodels, unsigned int index);
}
