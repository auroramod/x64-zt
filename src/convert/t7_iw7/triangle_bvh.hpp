#pragma once

namespace zonetool::t7
{
	namespace converter::iw7
	{
		class triangle_bvh
		{
		public:
			explicit triangle_bvh(std::vector<float> triangles);

			std::size_t size() const
			{
				return tris_.size() / 9;
			}

			bool any_in_box(const float lo[3], const float hi[3]) const;

			float last_crossing(const double a[3], const double b[3], double t_min, double t_max) const;

			bool blocked(const double a[3], const double b[3], double t_min, double t_max,
				const std::function<bool(std::uint32_t triangle, double u, double v)>& opaque) const;

		private:
			struct node
			{
				float lo[3];
				float hi[3];
				std::uint32_t first;
				std::uint32_t count;
			};

			std::vector<float> tris_;
			std::vector<std::uint32_t> order_;
			std::vector<node> nodes_;
		};
	}
}
