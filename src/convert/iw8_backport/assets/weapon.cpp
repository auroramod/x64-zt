#include <std_include.hpp>
#include "../include.hpp"
#include "weapon.hpp"

namespace zonetool::iw8::converter::backport::weapon
{
	namespace
	{
		std::unordered_set<std::string> zone_weapons;
		std::vector<NetConstStrings*> pending_weapon_lists;
	}

	void dump(WeaponCompleteDef* asset)
	{
		if (!asset->weapDef)
		{
			ZONETOOL_WARNING("Weapon \"%s\" has no 1.20 weapon def, the weapon is dropped", asset->name);
			remove_csv_row("weapon", asset->name);
			return;
		}

		zone_weapons.insert(asset->name);
		zonetool::iw8::dump_asset(ASSET_TYPE_WEAPON, asset);
	}

	void dump_net_const_strings(NetConstStrings* asset)
	{
		pending_weapon_lists.emplace_back(asset);
	}

	void dump_pending()
	{
		for (auto* asset : pending_weapon_lists)
		{
			std::vector<const char*> strings;
			for (auto i = 0u; i < asset->entryCount; ++i)
			{
				if (zone_weapons.contains(asset->stringList[i]))
				{
					strings.emplace_back(asset->stringList[i]);
				}
				else
				{
					ZONETOOL_WARNING("Net const strings \"%s\" drop weapon \"%s\", the zone does not have it", asset->name, asset->stringList[i]);
				}
			}

			auto converted = *asset;
			converted.entryCount = static_cast<unsigned int>(strings.size());
			converted.stringList = strings.empty() ? nullptr : strings.data();
			zonetool::iw8::net_const_strings::dump(&converted);
		}

		pending_weapon_lists.clear();
		zone_weapons.clear();
	}
}
