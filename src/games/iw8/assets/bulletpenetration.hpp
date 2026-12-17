#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class bullet_penetration
	{
	public:
		using struct_164 = BulletPenetration_164;
		static void read(zone_reader& reader, BulletPenetration* asset);
		static void read_164(zone_reader& reader, BulletPenetration_164* raw, BulletPenetration* asset);
	};
}
