#pragma once

#include "../map_entities.hpp"

namespace zonetool::t7
{
	namespace converter::iw7
	{
		namespace navmesh
		{
			std::vector<map_entities::entity> convert(const NavMeshData* asset, const std::string& bsp_name, const std::string& t7_entities);
		}
	}
}
