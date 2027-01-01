#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw7
{
	namespace xsurface
	{
		zonetool::iw7::XModelSurfs* convert(zonetool::iw5::XModelSurfs* asset, unsigned int vertex_lighting_index,
			utils::memory::allocator& allocator, const std::vector<bool>& double_sided = {});
		void dump(zonetool::iw5::XModelSurfs* asset, unsigned int vertex_lighting_index,
			const std::vector<bool>& double_sided = {});
	}
}
