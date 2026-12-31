#pragma once

#include "../include.hpp"

namespace zonetool::iw6::converter::iw7::sound
{
	zonetool::iw7::SndAliasList* convert(const std::string& name, utils::memory::allocator& allocator);
}
