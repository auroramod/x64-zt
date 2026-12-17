#pragma once

namespace zonetool::iw8::converter::backport::gfxworld
{
	struct white_color_block
	{
		unsigned int vertex_count{};
		std::vector<unsigned int> surf_data;
	};

	void dump(GfxWorld* asset);
	void dump_transient_zone(GfxWorldTransientZone* asset);
}
