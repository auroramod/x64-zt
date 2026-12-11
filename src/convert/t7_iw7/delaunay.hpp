#pragma once

#include <array>
#include <vector>

namespace zonetool::t7
{
	namespace converter::iw7::delaunay
	{
		constexpr std::uint32_t none = 0xFFFFFFFF;

		using point = std::array<double, 3>;

		struct mesh
		{
			std::vector<std::array<std::uint32_t, 4>> tets;
			std::vector<std::array<std::uint32_t, 4>> neighbours;
		};

		mesh tetrahedralize(const std::vector<point>& points); // points must be in general position up to double rounding: jitter lattice points first

		std::uint32_t locate(const mesh& m, const std::vector<point>& points, const point& p, std::uint32_t start);

		std::array<double, 4> barycentric(const mesh& m, const std::vector<point>& points, std::uint32_t t, const point& p);
	}
}
