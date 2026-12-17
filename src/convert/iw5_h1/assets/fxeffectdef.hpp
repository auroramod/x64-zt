#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::h1
{
	namespace fxeffectdef
	{
		zonetool::h1::FxEffectDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator);
		void dump(FxEffectDef* asset);
	}
}
