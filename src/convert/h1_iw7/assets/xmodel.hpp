#pragma once

#include <iw7/common/havok_builder.hpp>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace xmodel
		{
			int convert_surface_flags(int flags);
			std::vector<zonetool::iw7::havok::builder::triangle> collision_triangles(zonetool::h1::XModel* asset);
			void request_dynamic_physics(const std::string& model, float mass);
			void clear_dynamic_physics();

			zonetool::iw7::XModel* convert(zonetool::h1::XModel* asset, utils::memory::allocator& allocator);
			void dump(zonetool::h1::XModel* asset);
		}
	}
}
