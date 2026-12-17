#include <std_include.hpp>
#include "bulletpenetration.hpp"

namespace zonetool::iw8
{
	void bullet_penetration::read(zone_reader& reader, BulletPenetration* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.pop_stream();
	}

	void bullet_penetration::read_164(zone_reader& reader, BulletPenetration_164* raw, BulletPenetration* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(raw->name);
		reader.pop_stream();

		asset->name = raw->name;
		std::memcpy(asset->depthTable, raw->depthTable, sizeof(asset->depthTable));
	}
}
