#include <std_include.hpp>

#include "../include.hpp"
#include "collisiontile.hpp"

namespace zonetool::iw9::converter::jup::collisiontile
{
	void dump(CollisionTile* asset)
	{
		if (asset->staticModelCollision || asset->havokTileShapeDataSize)
		{
			ZONETOOL_WARNING("collisiontile \"%s\": static model collision and havok tile shapes are not converted", xhash_name(asset->name).data()); // TODO: JUP tile collision layout
		}
	}

	void dump_map_tile(const XHash& world_name)
	{
		zonetool::jup::CollisionTile converted{};
		converted.name.value = world_name.value;

		zonetool::jup::collision_tile::dump(&converted);
		add_csv_row(zonetool::jup::type_to_string(zonetool::jup::ASSET_TYPE_COLLISION_TILE), zonetool::jup::get_asset_name(zonetool::jup::ASSET_TYPE_COLLISION_TILE, &converted));
	}
}
