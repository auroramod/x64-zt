#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace fxeffectdef
	{
		zonetool::iw6::FxEffectDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator);
		void dump(FxEffectDef* asset);
	}
}
