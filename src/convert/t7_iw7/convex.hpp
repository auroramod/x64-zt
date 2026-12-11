#pragma once

#include <array>
#include <vector>

namespace zonetool::t7
{
	namespace converter::iw7::convex
	{
		using plane = std::array<float, 4>;

		struct face
		{
			plane p;
			std::vector<unsigned int> indices;
		};

		struct hull
		{
			std::vector<std::array<float, 3>> vertices;
			std::vector<face> faces;
		};

		bool from_planes(const std::vector<plane>& planes, hull& out);

		bool closed_from_planes(const std::vector<plane>& planes, hull& out);
	}
}
