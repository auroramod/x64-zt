#pragma once

#include "havok.hpp"

namespace zonetool::jup::converter::t10::physics
{
	zonetool::t10::PhysicsAsset* reference(const PhysicsAsset* asset, utils::memory::allocator& allocator);
	zonetool::t10::XModelDetailCollision* reference(const XModelDetailCollision* asset, utils::memory::allocator& allocator);
	unsigned int convert_body_contents(unsigned int contents);
	void dump_missing_jup_collision();
	void dump(PhysicsAsset* asset);
	void dump(PhysicsAsset* asset, std::uint64_t name, const havok::shape_list& shapes, unsigned short shape_index);
	void dump(PhysicsFXShape* asset);
	void dump(XModelDetailCollision* asset);
}
