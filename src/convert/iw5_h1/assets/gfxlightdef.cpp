#include <std_include.hpp>
#include "../include.hpp"
#include "gfxlightdef.hpp"

#include <h1/assets/gfxlightdef.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace gfxlightdef
	{
		zonetool::h1::GfxLightDef* GenerateH1GfxLightDef(GfxLightDef* asset, utils::memory::allocator& mem)
		{
			auto* h1_asset = mem.allocate<zonetool::h1::GfxLightDef>();
			h1_asset->name = asset->name.get();
			if (asset->attenuation.image && asset->attenuation.image->name.get() && *asset->attenuation.image->name.get())
			{
				h1_asset->attenuation.image = mem.allocate<zonetool::h1::GfxImage>();
				h1_asset->attenuation.image->name = asset->attenuation.image->name.get();
			}
			else
			{
				h1_asset->attenuation.image = mem.allocate<zonetool::h1::GfxImage>();
				h1_asset->attenuation.image->name = "default";
			}
			h1_asset->attenuation.samplerState = asset->attenuation.samplerState;
			if (asset->cucoloris.image)
			{
				h1_asset->cucoloris.image = mem.allocate<zonetool::h1::GfxImage>();
				h1_asset->cucoloris.image->name = asset->cucoloris.image->name.get();
			}
			h1_asset->cucoloris.samplerState = asset->cucoloris.samplerState;
			h1_asset->lmapLookupStart = asset->lmapLookupStart;
			return h1_asset;
		}

		zonetool::h1::GfxLightDef* convert(GfxLightDef* asset, utils::memory::allocator& allocator)
		{
			// generate h1 lightdef
			return GenerateH1GfxLightDef(asset, allocator);
		}

		void dump(GfxLightDef* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::gfx_light_def::dump(converted_asset);
		}
	}
}
