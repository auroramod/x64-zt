#pragma once

#include "element.hpp"

namespace zonetool::t7::converter::h1::effects
{
	struct placed_light
	{
		std::array<float, 3> origin;
		float radius;
	};

	int count_same_lights(std::span<const FxElemDef> elems, const FxElemDef* light); // 0 when an earlier element is the same
	std::optional<steady_light> make_steady_light(const FxElemDef* light, int count);
	float find_light_radius(const FxElemDef* light);
	float find_light_reach(const std::vector<placed_light>& lights); // in radii, 0 when every light fits
	void limit_light_reach(const element_context& context, target::FxElemDef& result);
}
