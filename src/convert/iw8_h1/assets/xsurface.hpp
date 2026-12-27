#pragma once
#include "../include.hpp"

namespace zonetool::iw8::converter::h1::xsurface
{
	struct tangent_frame
	{
		std::array<float, 3> normal;
		std::array<float, 3> tangent;
		float binormal_sign;
	};

	bool dump(const XModelSurfs* asset, unsigned int vertex_lighting_index);
}
