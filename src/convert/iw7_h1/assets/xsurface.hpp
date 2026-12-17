#pragma once

namespace zonetool::iw7::converter::h1::xsurface
{
	zonetool::h1::XModelSurfs* convert(const XModelSurfs* asset, unsigned int vertex_lighting_index, utils::memory::allocator& allocator);
	void dump(const XModelSurfs* asset, unsigned int vertex_lighting_index);
	bool is_dumped(const std::string& name);
}
