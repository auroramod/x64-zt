#pragma once
#include "../../include.hpp"

#include <core/formats/shaders/sm3_to_dxbc.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		zonetool::iw6::MaterialVertexDeclaration* convert_vertex_decl(const MaterialVertexDeclaration* asset, const std::vector<d3d9_shader::declaration>& inputs,
			bool is_world, utils::memory::allocator& allocator);
	}
}
