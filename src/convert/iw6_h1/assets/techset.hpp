#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	zonetool::h1::MaterialTechniqueSet* convert(MaterialTechniqueSet* asset, utils::memory::allocator& allocator);
	void dump_statebits_map(const std::string& techset, const std::string& material, GfxStateBits* map, unsigned char count, unsigned char lit_state);
	void dump(MaterialTechniqueSet* asset);
}
