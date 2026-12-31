#include <std_include.hpp>

#include "../include.hpp"
#include "physpreset.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace physpreset
	{
		zonetool::iw4::PhysPreset* convert(zonetool::iw3::PhysPreset* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::PhysPreset>();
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
			return new_asset;
		}
	}
}
