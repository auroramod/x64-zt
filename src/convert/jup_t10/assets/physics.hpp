#pragma once

#include "havok.hpp"

namespace zonetool::jup::converter::t10::physics
{
	void dump(PhysicsAsset* asset);
	void dump(PhysicsAsset* asset, std::uint64_t name, const havok::shape_list& shapes, unsigned short shape_index);
	void dump(PhysicsFXShape* asset);
	void dump(XModelDetailCollision* asset);
}
