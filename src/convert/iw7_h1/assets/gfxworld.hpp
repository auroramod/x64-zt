#pragma once

namespace zonetool::iw7::converter::h1::gfxworld
{
	void dump(GfxWorld* asset);
	void add_transient_zone(GfxWorldTransientZone* zone);
	void reference_assets();
	void finish();
}
