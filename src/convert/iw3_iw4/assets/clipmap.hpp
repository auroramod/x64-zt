#pragma once
#include "../include.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace clipmap
	{
		void compute_bounds(zonetool::iw4::Bounds& bounds, const float* mins, const float* maxs);
		bool needs_crate_model(const std::string& map_name);
		zonetool::iw4::Bounds get_crate_bounds(float padding);
		zonetool::iw4::clipMap_t* convert(zonetool::iw3::clipMap_t* asset, x86::allocator& allocator);
	}
}
