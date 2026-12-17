#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace material
	{
		enum techset_map_index_e
		{
			opaque,
			decal,
			decal_impact,
			trans,
			count,
		};

		struct techset_map
		{
			std::string techset[techset_map_index_e::count];
		};

		void dump(Material* asset);
	}
}
