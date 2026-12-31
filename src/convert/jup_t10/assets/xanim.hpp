#pragma once

namespace zonetool::jup::converter::t10::xanim
{
	bool is_supported(const XAnimParts* asset);
	void dump(XAnimParts* asset);
}
