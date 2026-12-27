#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace fxworld
	{
		zonetool::iw6::FxWorld* convert(FxWorld* asset, utils::memory::allocator& allocator);
		void dump(FxWorld* asset);
		std::set<std::string> get_glass_effects(const FxWorld* asset);
	}
}
