#pragma once

#include "techset_catalog.hpp"

namespace zonetool::t10::converter::sat::native_shaders
{
	struct native_techset;
}

namespace zonetool::t10::converter::sat::material
{
	std::optional<unsigned char> convert_texture_slot(unsigned int slot);
	std::optional<unsigned char> convert_constant_slot(unsigned int slot);
	bool is_same_constant(unsigned int slot);
	target::Material convert(Material* asset, const techset_catalog::techset* techset, utils::memory::allocator& allocator,
		const native_shaders::native_techset* native = nullptr);
	void dump(Material* asset);
}
