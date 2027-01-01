#include <std_include.hpp>
#include "../include.hpp"
#include "soundcurve.hpp"

#include <iw6/assets/soundcurve.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace soundcurve
	{
		zonetool::iw6::SndCurve* GenerateIW6SoundCurve(SndCurve* asset, utils::memory::allocator& mem)
		{
			auto* iw6_asset = mem.allocate<zonetool::iw6::SndCurve>();

			iw6_asset->name = asset->filename.get();
			iw6_asset->knotCount = asset->knotCount;
			memcpy(iw6_asset->knots, asset->knots, sizeof(zonetool::iw5::vec2_t[16]));

			return iw6_asset;
		}

		zonetool::iw6::SndCurve* convert(SndCurve* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 asset
			return GenerateIW6SoundCurve(asset, allocator);
		}

		void dump(SndCurve* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::sound_curve::dump(converted_asset);
		}
	}
}
