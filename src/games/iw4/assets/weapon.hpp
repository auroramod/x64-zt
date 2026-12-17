#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class weapon
	{
	public:
		static void read(zone_reader32& reader, WeaponCompleteDef* asset);
	};

	class tracer
	{
	public:
		static void read(zone_reader32& reader, TracerDef* asset);
	};
}
