#include <std_include.hpp>
#include "../include.hpp"
#include "soundcurve.hpp"

#include <h1/assets/soundcurve.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace soundcurve
	{
		zonetool::h1::SndCurve* GenerateH1SoundCurve(SndCurve* asset, utils::memory::allocator& mem)
		{
			auto* h1_asset = mem.allocate<zonetool::h1::SndCurve>();

			h1_asset->name = asset->filename.get();
			h1_asset->knotCount = asset->knotCount;
			memcpy(h1_asset->knots, asset->knots, sizeof(zonetool::iw5::vec2_t[16]));

			return h1_asset;
		}

		zonetool::h1::SndCurve* convert(SndCurve* asset, utils::memory::allocator& allocator)
		{
			// generate h1 asset
			return GenerateH1SoundCurve(asset, allocator);
		}

		void dump(SndCurve* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::sound_curve::dump(converted_asset);
		}
	}
}
