#include <std_include.hpp>

#include "../include.hpp"
#include "impactfx.hpp"
#include "vfx.hpp"

namespace zonetool::iw8::converter::iw9::impactfx
{
	namespace target = zonetool::iw9;

	constexpr auto fallback_table = "default";

	namespace
	{
		const std::array<impact_type, 52> impact_types
		{{
			{"none", true, IMPACT_TYPE_NONE},
			{"bullet_small", true, IMPACT_TYPE_BULLET_SMALL},
			{"bullet_medium", true, IMPACT_TYPE_BULLET_MEDIUM},
			{"bullet_large", true, IMPACT_TYPE_BULLET_LARGE},
			{"bullet_ap", true, IMPACT_TYPE_BULLET_AP},
			{"bullet_explode", true, IMPACT_TYPE_BULLET_EXPLODE},
			{"shotgun", true, IMPACT_TYPE_SHOTGUN},
			{"shotgun_explode", true, IMPACT_TYPE_SHOTGUN_EXPLODE},
			{"knife_stick", true, IMPACT_TYPE_KNIFE_STICK},
			{"grenade_bounce", true, IMPACT_TYPE_GRENADE_BOUNCE},
			{"grenade_explode", true, IMPACT_TYPE_GRENADE_EXPLODE},
			{"grenade_explode_small", true, IMPACT_TYPE_GRENADE_EXPLODE_SMALL},
			{"concuss_grenade", false, {}},
			{"rocket_explode", true, IMPACT_TYPE_ROCKET_EXPLODE},
			{"rocket_explode_small", true, IMPACT_TYPE_ROCKET_EXPLODE_SMALL},
			{"projectile_dud", true, IMPACT_TYPE_PROJECTILE_DUD},
			{"veh_bullet_medium", true, IMPACT_TYPE_VEH_BULLET_MEDIUM},
			{"veh_bullet_explode", true, IMPACT_TYPE_VEH_BULLET_EXPLODE},
			{"veh_missile_explode", true, IMPACT_TYPE_VEH_MISSILE_EXPLODE},
			{"bullet_ricochet_small", true, IMPACT_TYPE_BULLET_RICOCHET_SMALL},
			{"arcane_red", true, {}},
			{"arcane_green", true, {}},
			{"arcane_yellow", true, {}},
			{"arcane_pink", true, {}},
			{"arcane_blue", true, {}},
			{"water", true, {}},
			{"rock_1", true, {}},
			{"rock_2", true, {}},
			{"rock_3", true, {}},
			{"rock_4", true, {}},
			{"dlc_1", true, {}},
			{"dlc_2", true, {}},
			{"dlc_3", true, {}},
			{"dlc_4", true, {}},
			{"dragonsbreath", false, {}},
			{"25mm_kinetic", false, {}},
			{"25mm_kinetic_mp", false, {}},
			{"25mm_kinetic_proj_mp", false, {}},
			{"40mm_kinetic_mp", false, {}},
			{"40mm_explosive", false, {}},
			{"30mm_kinetic", false, {}},
			{"air_hydra70_expl", false, {}},
			{"air_gatling_50g", false, {}},
			{"gunship_hellfire", false, {}},
			{"gunship_hellfire_mp", false, {}},
			{"bullet_small_stim", false, {}},
			{"bullet_medium_incendiary", false, {}},
			{"flashbang", false, {}},
			{"bullet_large_explosive", false, {}},
			{"bullet_snakeshot", false, {}},
			{"bullet_medium_ufo", false, {}},
			{"bullet_large_ufo", false, {}},
		}};

		template <std::size_t Count>
		bool has_effects(const FxCombinedDef (&effects)[Count])
		{
			return std::ranges::any_of(effects, [](const FxCombinedDef& effect) { return effect.particleSystemDef != nullptr; });
		}

		bool has_effects(const FxImpactPack* packs)
		{
			if (!packs)
			{
				return false;
			}

			for (auto i = 0; i < 2; i++)
			{
				if (has_effects(packs[i].nonflesh) || has_effects(packs[i].flesh))
				{
					return true;
				}
			}

			return false;
		}

		void convert_packs(const FxImpactPack* packs, const bool exit, target::ImpactFxTable& table, utils::memory::allocator& allocator)
		{
			if (!packs)
			{
				return;
			}

			for (auto i = 0; i < 2; i++)
			{
				for (auto surface = 0; surface < 64; surface++)
				{
					auto& slots = exit ? table.unknown10[surface].unknown10 : table.unknown10[surface].unknown0;
					slots[i] = vfx::reference(packs[i].nonflesh[surface].particleSystemDef, allocator);
				}

				for (auto surface = 0; surface < 23; surface++)
				{
					auto& slots = exit ? table.unknown810[surface].unknown10 : table.unknown810[surface].unknown0;
					slots[i] = vfx::reference(packs[i].flesh[surface].particleSystemDef, allocator);
				}
			}
		}

		target::ImpactFxTable* convert_table(const FxImpactEntry& entry, const std::string& name, utils::memory::allocator& allocator)
		{
			const auto table = allocator.allocate<target::ImpactFxTable>();
			table->name = target::xhash_named(name);
			convert_packs(entry.normal, false, *table, allocator);
			convert_packs(entry.exit, true, *table, allocator);
			return table;
		}

		void warn_unmapped(const FxImpactTable* asset, const std::string& name)
		{
			auto unmapped = 0u;
			for (auto i = 0u; i < asset->impactTypeCount; i++)
			{
				const auto mapped = std::ranges::any_of(impact_types, [i](const impact_type& type) { return type.source == i; });
				if (!mapped && (has_effects(asset->table[i].normal) || has_effects(asset->table[i].exit)))
				{
					unmapped++;
				}
			}

			if (unmapped)
			{
				ZONETOOL_WARNING("impactfx \"%s\": %u IW8 impact types with effects have no proven IW9 impact type and are dropped", name.data(), unmapped);
			}
		}
	}

	void dump(FxImpactTable* asset, const std::string& name)
	{
		utils::memory::allocator allocator;
		const auto result = allocator.allocate<target::ImpactTypeToImpactFxTable>();
		result->name = target::xhash_named(name);
		result->count = static_cast<int>(impact_types.size());
		result->names = allocator.allocate_array<const char*>(impact_types.size());
		result->genericToRegistered = allocator.allocate_array<unsigned int>(impact_types.size());
		result->tables = allocator.allocate_array<target::ImpactFxTable*>(impact_types.size());
		result->runtimeCacheSize = result->count * 0x2B0; // sub_5E836B0
		result->runtimeCache = allocator.allocate_array<unsigned char>(result->runtimeCacheSize);

		auto registered = 0u;
		auto missing = 0u;
		for (auto i = 0u; i < impact_types.size(); i++)
		{
			const auto& type = impact_types[i];
			result->names[i] = type.name;
			result->genericToRegistered[i] = type.registered ? registered : 0xFFFFFFFF;
			if (type.registered)
			{
				result->registeredToGeneric[registered++] = static_cast<int>(i);
			}

			if (!type.source || *type.source >= asset->impactTypeCount)
			{
				missing++;
				continue;
			}

			const auto& entry = asset->table[*type.source];
			if (!has_effects(entry.normal) && !has_effects(entry.exit))
			{
				continue;
			}

			const auto table_name = std::format("{}_{}", name, type.name);
			result->tables[i] = convert_table(entry, table_name, allocator);
			target::impact_fx_table::dump(result->tables[i]);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_IMPACTFXTABLE), table_name);
		}

		if (missing)
		{
			ZONETOOL_WARNING("impactfx \"%s\": %u IW9 impact types have no IW8 source and get no effects table", name.data(), missing);
		}

		warn_unmapped(asset, name);
		target::impact_type_to_impact_fx_table::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_IMPACTTYPETOIMPACTFXTABLE), name);
	}

	void dump(FxImpactTable* asset)
	{
		dump(asset, asset->name);
	}

	void dump_fallback(const std::string& map_name)
	{
		if (has_csv_row(target::type_to_string(target::ASSET_TYPE_IMPACTTYPETOIMPACTFXTABLE), map_name))
		{
			return;
		}

		auto* source = static_cast<FxImpactTable*>(db_find_asset(ASSET_TYPE_IMPACT_FX, fallback_table));
		FxImpactTable empty{};
		if (!source)
		{
			ZONETOOL_WARNING("impactfx \"%s\": the map has no impactfx and IW8 impactfx \"%s\" is not loaded, writing a table without effects",
				map_name.data(), fallback_table);
			empty.name = map_name.data();
			source = &empty;
		}
		else
		{
			ZONETOOL_WARNING("impactfx \"%s\": the map has no impactfx, using IW8 impactfx \"%s\"", map_name.data(), fallback_table);
		}

		dump(source, map_name);
	}
}
