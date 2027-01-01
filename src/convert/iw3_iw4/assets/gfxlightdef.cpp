#include <std_include.hpp>

#include "../include.hpp"
#include "gfxlightdef.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace gfxlightdef
	{
		zonetool::iw4::GfxLightDef* convert(zonetool::iw3::GfxLightDef* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::GfxLightDef>();
			COPY_POINTER_RAW(name);
			if (asset->attenuation.image)
			{
				const auto image = allocator.allocate<zonetool::iw4::GfxImage>();
				image->name.value = asset->attenuation.image->name.value;
				new_asset->attenuation.image = image;
			}

			new_asset->attenuation.samplerState = asset->attenuation.samplerState;
			COPY_VALUE(lmapLookupStart);
			return new_asset;
		}
	}
}
