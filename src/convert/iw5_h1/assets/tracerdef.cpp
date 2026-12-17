#include <std_include.hpp>
#include "../include.hpp"
#include "tracerdef.hpp"

#include <h1/assets/tracerdef.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace tracer_def
	{
		zonetool::h1::TracerDef* GenerateH1TracerDef(TracerDef* asset, utils::memory::allocator& mem)
		{
			auto* h1_asset = mem.allocate<zonetool::h1::TracerDef>();

			h1_asset->name = asset->name.get();
			h1_asset->material = name_reference<zonetool::h1::Material>(native(asset->material), mem);
			h1_asset->effectDef = nullptr;
			h1_asset->drawInterval = asset->drawInterval;
			h1_asset->speed = asset->speed;
			h1_asset->beamLength = asset->beamLength;
			h1_asset->beamWidth = asset->beamWidth;
			h1_asset->screwRadius = asset->screwRadius;
			h1_asset->screwDist = asset->screwDist;
			memcpy(h1_asset->colors, asset->colors, sizeof(asset->colors));

			return h1_asset;
		}

		zonetool::h1::TracerDef* convert(TracerDef* asset, utils::memory::allocator& allocator)
		{
			// generate h1 asset
			return GenerateH1TracerDef(asset, allocator);
		}

		void dump(TracerDef* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::tracer_def::dump(converted_asset);
		}
	}
}
