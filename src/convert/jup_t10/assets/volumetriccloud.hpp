#pragma once

namespace zonetool::jup::converter::t10::volumetriccloud
{
	void dump(const VolumetricCloud* asset);
	zonetool::t10::VolumetricCloud* map_reference(utils::memory::allocator& allocator);
}
