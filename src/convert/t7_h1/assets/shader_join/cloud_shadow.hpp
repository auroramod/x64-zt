#pragma once

#include <shader-tool/shader.hpp>

namespace zonetool::t7::converter::h1::shader_join
{
	bool shade_live_sun(std::vector<alys::shader::detail::instruction_t>& light, std::uint32_t work); // the primary lightmap holds the clouds in its second channel
}
