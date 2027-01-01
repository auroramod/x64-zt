#pragma once

#include "stage.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	template <typename Dimension, typename... Args>
	void sample_level(alys::shader::assembler& a, const Dimension dimension, Args&&... args)
	{
		a.set_resource_dimension(dimension);
		a.set_resource_return_type(asm_::t_float, asm_::t_float, asm_::t_float, asm_::t_float);
		a.sample_l_indexable(std::forward<Args>(args)...);
	}
}
