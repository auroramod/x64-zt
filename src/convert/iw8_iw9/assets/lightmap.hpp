#pragma once

namespace zonetool::iw8::converter::iw9::lightmap
{
	struct rect
	{
		unsigned int lightmap;
		unsigned int x;
		unsigned int y;
		unsigned int width;
		unsigned int height;

		auto operator<=>(const rect&) const = default;
	};

	struct placement
	{
		rect source;
		unsigned int page;
		unsigned int x;
		unsigned int y;
	};

	struct atlas
	{
		unsigned int page_size{};
		unsigned int page_count{};
		std::vector<placement> placements;
		std::vector<unsigned short> surface_pages;
	};

	struct surface_charts
	{
		std::vector<rect> rects;
		std::vector<unsigned int> vertex_rects;
	};
}

namespace zonetool::iw8::converter::iw9::gfxworld
{
	struct zone_geometry;
}

namespace zonetool::iw8::converter::iw9::lightmap
{
	atlas repack(const GfxWorld* world, gfxworld::zone_geometry& geometry);
	bool convert(const atlas& atlas, zonetool::iw9::GfxLightmapAtlasDataTemp* result, utils::memory::allocator& allocator);
}
