#include <std_include.hpp>
#include "../include.hpp"
#include "physpreset.hpp"

#include <iw6/assets/physpreset.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace physpreset
	{
		zonetool::iw6::PhysPreset* GenerateIW6Asset(PhysPreset* asset, utils::memory::allocator& mem)
		{
			auto* iw6_asset = mem.allocate<zonetool::iw6::PhysPreset>();
			
			iw6_asset->name = asset->name.get();
			iw6_asset->type = asset->type; // convert?
			iw6_asset->mass = asset->mass;
			iw6_asset->bounce = asset->bounce;
			iw6_asset->friction = asset->friction;
			iw6_asset->bulletForceScale = asset->bulletForceScale;
			iw6_asset->explosiveForceScale = asset->explosiveForceScale;
			iw6_asset->sndAliasPrefix = asset->sndAliasPrefix;
			iw6_asset->piecesSpreadFraction = asset->piecesSpreadFraction;
			iw6_asset->piecesUpwardVelocity = asset->piecesUpwardVelocity;
			iw6_asset->minMomentum = asset->minMomentum;
			iw6_asset->maxMomentum = asset->maxMomentum;
			iw6_asset->minPitch = asset->minPitch;
			iw6_asset->maxPitch = asset->maxPitch;
			iw6_asset->volumeType = static_cast<zonetool::iw6::PhysPresetScaling>(asset->volumeType);
			iw6_asset->pitchType = static_cast<zonetool::iw6::PhysPresetScaling>(asset->pitchType);
			iw6_asset->tempDefaultToCylinder = asset->tempDefaultToCylinder;
			iw6_asset->perSurfaceSndAlias = asset->perSurfaceSndAlias;

			return iw6_asset;
		}

		zonetool::iw6::PhysPreset* convert(PhysPreset* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 asset
			return GenerateIW6Asset(asset, allocator);
		}

		void dump(PhysPreset* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::phys_preset::dump(converted_asset);
		}
	}
}
