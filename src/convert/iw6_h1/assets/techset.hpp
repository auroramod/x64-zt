#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	zonetool::h1::MaterialTechniqueSet* convert(MaterialTechniqueSet* asset, utils::memory::allocator& allocator);
	zonetool::h1::GfxStateBits convert_statebits(const GfxStateBits& statebits, const std::string& material);
	void dump_statebits_map(const std::string& techset, const std::string& material, GfxStateBits* map, unsigned char count, unsigned char lit_state);
	void dump(MaterialTechniqueSet* asset);
}
