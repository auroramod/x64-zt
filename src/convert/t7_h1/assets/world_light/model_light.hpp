#pragma once

#include "../gfxworld.hpp"
#include "light_scene.hpp"

namespace zonetool::t7::converter::h1::world_light::model_light
{
	std::vector<float> measure_errors(const gfxworld::world_build& build, const light_scene& scene, std::span<const unsigned int> instances);
}
