#include <std_include.hpp>
#include "equipsndtable.hpp"

namespace zonetool::iw9
{
	namespace
	{
		template <typename Walk>
		void walk_chances(Walk& walk, EquipmentChanceRattleTypes*& field, const unsigned int cloth_count, const EquipmentSoundTable& asset)
		{
			const auto cloth_types = walk.array(field, cloth_count, 7);
			if (!cloth_types)
			{
				return;
			}

			for (auto i = 0u; i < cloth_count; i++)
			{
				const auto rattle_types = walk.array(cloth_types[i].chances, asset.numWeaponRattleTypes, 7);
				if (!rattle_types)
				{
					continue;
				}

				for (auto j = 0u; j < asset.numWeaponRattleTypes; j++)
				{
					walk.array(rattle_types[j].chances, asset.numMoveTypes, 3);
				}
			}
		}

		template <typename Walk>
		void walk_cloth_sound_sets(Walk& walk, EquipmentClothSoundSets& sets, const EquipmentSoundTable& asset)
		{
			const auto count = sets.numClothTypes;
			if (const auto cloth_types = walk.array(sets.clothTypes, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.string(cloth_types[i].foleyName);
					walk.string(cloth_types[i].footstepName);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, cloth_types[i].unknown10);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, cloth_types[i].unknown18);
				}
			}

			walk.array(sets.mvmtClothFootstepSoundSets, count, 7);
			walk.array(sets.mvmtClothFootstepCeilingSoundSets, count, 7);
			walk.array(sets.unknown20, count, 7);
			walk.array(sets.unknown28, count, 7);

			if (const auto foley = walk.array(sets.mvmtClothFoleySoundSets, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.array(foley[i].soundSetsPre, asset.numMoveTypes, 7);
					walk.array(foley[i].soundSetsPost, asset.numMoveTypes, 7);
				}
			}

			walk.array(sets.mvmtMantleSoundSets, count, 7);
			walk.array(sets.mvmtStanceSoundSets, count, 7);
			walk.array(sets.meleeAttackVMSoundSets, count, 7);
			walk.array(sets.meleeAttackWMSoundSets, count, 7);
			walk.array(sets.meleeCharacterSoundSets, count, 7);
		}
	}

	template <typename Walk>
	void equipment_sound_table::walk(Walk walk, EquipmentSoundTable& asset)
	{
		const auto sets = walk.array(asset.clothSoundSets, 5, 7);
		if (sets)
		{
			for (auto i = 0; i < 5; i++)
			{
				walk_cloth_sound_sets(walk, sets[i], asset);
			}
		}

		if (const auto rattle_types = walk.array(asset.weaponRattleTypes, asset.numWeaponRattleTypes, 7))
		{
			for (auto i = 0u; i < asset.numWeaponRattleTypes; i++)
			{
				walk.string(rattle_types[i].szName);
			}
		}

		const auto cloth_count = asset.clothSoundSets->numClothTypes;
		walk_chances(walk, asset.chancesPLR, cloth_count, asset);
		walk_chances(walk, asset.chancesNPC, cloth_count, asset);
		walk_chances(walk, asset.unknown38, cloth_count, asset);

		if (const auto rattle = walk.array(asset.mvmtRattleSoundSets, cloth_count, 7))
		{
			for (auto i = 0u; i < cloth_count; i++)
			{
				walk.array(rattle[i].soundSets, asset.numMoveTypes, 7);
			}
		}

		walk.array(asset.mvmtAccentSoundSets.soundSets, asset.numMoveTypes, 7);
	}

	template class walked_asset<equipment_sound_table, EquipmentSoundTable, ASSET_TYPE_EQUIPMENT_SND_TABLE>;
}
