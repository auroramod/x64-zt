#pragma once

namespace zonetool::iw8::converter::iw9::tacticalgraph
{
	zonetool::iw9::TacticalGraphData* convert(TacticalGraphData* asset, utils::memory::allocator& allocator);
	void dump(TacticalGraphData* asset);
}
