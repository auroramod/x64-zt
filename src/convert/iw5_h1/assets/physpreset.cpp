#include <std_include.hpp>
#include "../include.hpp"
#include "physpreset.hpp"

#include <h1/assets/physpreset.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace physpreset
	{
		zonetool::h1::PhysPreset* GenerateH1Asset(PhysPreset* asset, utils::memory::allocator& mem)
		{
			auto* h1_asset = mem.allocate<zonetool::h1::PhysPreset>();
			
			h1_asset->name = asset->name.get();
			h1_asset->type = asset->type; // convert?
			h1_asset->mass = asset->mass;
			h1_asset->bounce = asset->bounce;
			h1_asset->friction = asset->friction;
			h1_asset->bulletForceScale = asset->bulletForceScale;
			h1_asset->explosiveForceScale = asset->explosiveForceScale;
			h1_asset->explosiveSpinScale = 0.0f;
			h1_asset->contents = 42001553;
			h1_asset->sndAliasPrefix = asset->sndAliasPrefix;
			h1_asset->piecesSpreadFraction = asset->piecesSpreadFraction;
			h1_asset->piecesUpwardVelocity = asset->piecesUpwardVelocity;
			h1_asset->minMomentum = asset->minMomentum;
			h1_asset->maxMomentum = asset->maxMomentum;
			h1_asset->minPitch = asset->minPitch;
			h1_asset->maxPitch = asset->maxPitch;
			h1_asset->volumeType = static_cast<zonetool::h1::PhysPresetScaling>(asset->volumeType);
			h1_asset->pitchType = static_cast<zonetool::h1::PhysPresetScaling>(asset->pitchType);
			h1_asset->tempDefaultToCylinder = asset->tempDefaultToCylinder;
			h1_asset->perSurfaceSndAlias = asset->perSurfaceSndAlias;

			return h1_asset;
		}

		zonetool::h1::PhysPreset* convert(PhysPreset* asset, utils::memory::allocator& allocator)
		{
			// generate h1 asset
			return GenerateH1Asset(asset, allocator);
		}

		void dump(PhysPreset* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::phys_preset::dump(converted_asset);
		}
	}
}
