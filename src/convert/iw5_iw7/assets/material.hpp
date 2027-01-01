#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw7
{
	namespace material
	{
		bool needs_front_facing_double_sided(const zonetool::iw5::Material* asset);
		void dump(zonetool::iw5::Material* asset, bool coplanar_decal = false);
	}
}
