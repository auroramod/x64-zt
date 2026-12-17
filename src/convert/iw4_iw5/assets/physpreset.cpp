#include <std_include.hpp>

#include "../include.hpp"
#include "physpreset.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace physpreset
	{
		zonetool::iw5::PhysPreset* convert(zonetool::iw4::PhysPreset* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::PhysPreset>();

			COPY_POINTER_RAW(name);
			COPY_VALUE(type);
			COPY_VALUE(mass);
			COPY_VALUE(bounce);
			COPY_VALUE(friction);
			COPY_VALUE(bulletForceScale);
			COPY_VALUE(explosiveForceScale);
			COPY_POINTER_RAW(sndAliasPrefix);
			COPY_VALUE(piecesSpreadFraction);
			COPY_VALUE(piecesUpwardVelocity);
			COPY_VALUE(tempDefaultToCylinder);

			new_asset->minMomentum = 250.0f; // stock iw5 presets
			new_asset->maxMomentum = 250.0f;
			new_asset->minPitch = 1.0f;
			new_asset->maxPitch = 1.0f;
			new_asset->volumeType = zonetool::iw5::PHYSPRESET_SCALING_LINEAR;
			new_asset->pitchType = zonetool::iw5::PHYSPRESET_SCALING_LINEAR;
			new_asset->perSurfaceSndAlias = false;

			return new_asset;
		}
	}
}
