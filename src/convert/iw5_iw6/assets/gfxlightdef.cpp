#include <std_include.hpp>
#include "../include.hpp"
#include "gfxlightdef.hpp"

#include <iw6/assets/gfxlightdef.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace gfxlightdef
	{
		zonetool::iw6::GfxLightDef* GenerateIW6GfxLightDef(GfxLightDef* asset, utils::memory::allocator& mem)
		{
			auto* iw6_asset = mem.allocate<zonetool::iw6::GfxLightDef>();
			iw6_asset->name = asset->name.get();
			if (asset->attenuation.image && asset->attenuation.image->name.get() && *asset->attenuation.image->name.get())
			{
				iw6_asset->attenuation.image = mem.allocate<zonetool::iw6::GfxImage>();
				iw6_asset->attenuation.image->name = asset->attenuation.image->name.get();
			}
			else
			{
				iw6_asset->attenuation.image = mem.allocate<zonetool::iw6::GfxImage>();
				iw6_asset->attenuation.image->name = "default";
			}
			iw6_asset->attenuation.samplerState = asset->attenuation.samplerState;
			if (asset->cucoloris.image)
			{
				iw6_asset->cucoloris.image = mem.allocate<zonetool::iw6::GfxImage>();
				iw6_asset->cucoloris.image->name = asset->cucoloris.image->name.get();
			}
			iw6_asset->cucoloris.samplerState = asset->cucoloris.samplerState;
			iw6_asset->lmapLookupStart = asset->lmapLookupStart;
			return iw6_asset;
		}

		zonetool::iw6::GfxLightDef* convert(GfxLightDef* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 lightdef
			return GenerateIW6GfxLightDef(asset, allocator);
		}

		void dump(GfxLightDef* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::gfx_light_def::dump(converted_asset);
		}
	}
}
