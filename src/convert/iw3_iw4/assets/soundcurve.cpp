#include <std_include.hpp>

#include "../include.hpp"
#include "soundcurve.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace soundcurve
	{
		zonetool::iw4::SndCurve* convert(zonetool::iw3::SndCurve* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::SndCurve>();
			COPY_POINTER_RAW(filename);
			new_asset->knotCount = static_cast<unsigned short>(asset->knotCount);
			for (auto i = 0; i < asset->knotCount; i++)
			{
				new_asset->knots[i][0] = asset->knots[i][0];
				new_asset->knots[i][1] = asset->knots[i][1];
			}
			return new_asset;
		}
	}
}
