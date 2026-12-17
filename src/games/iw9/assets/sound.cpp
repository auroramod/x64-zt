#include <std_include.hpp>
#include "sound.hpp"
#include "sndasset.hpp"

namespace zonetool::iw9
{
	namespace
	{
		template <typename Walk>
		void walk_curve(Walk& walk, SndCurve& curve)
		{
			if (const auto keys = walk.array(curve.keys, curve.keyCount, 7))
			{
				for (auto i = 0u; i < curve.keyCount; i++)
				{
					walk.array(keys[i].values, keys[i].valueCount, 3);
					walk.array(keys[i].data, keys[i].dataSize, 0);
				}
			}
		}

		template <typename Walk>
		void walk_tables(Walk& walk, SndBankTables& tables)
		{
			walk.array(tables.unknown8, tables.unknown8Count, 7);
			walk.array(tables.unknown18, tables.unknown18Count, 7);
			walk.array(tables.unknown28, tables.unknown28Count, 7);
			walk.array(tables.unknown38, tables.unknown38Count, 7);
			walk.array(tables.unknown48, tables.unknown48Count, 7);
			walk.array(tables.unknown58, tables.unknown58Count, 7);
			if (const auto entries = walk.array(tables.unknown68, tables.unknown68Count, 7))
			{
				for (auto i = 0u; i < tables.unknown68Count; i++)
				{
					walk.string(entries[i].name);
				}
			}
			walk.array(tables.unknown78, tables.unknown78Count, 7);
			if (const auto entries = walk.array(tables.unknown88, tables.unknown88Count, 7))
			{
				for (auto i = 0u; i < tables.unknown88Count; i++)
				{
					walk.string(entries[i].name);
				}
			}
			walk.array(tables.unknown98, tables.unknown98Count, 7);
			walk.array(tables.unknownA8, tables.unknownA8Count, 7);
			walk.array(tables.unknownB8, tables.unknownB8Count, 7);
			walk.array(tables.unknownC8, tables.unknownC8Count, 7);
			walk.array(tables.unknownD8, tables.unknownD8Count, 7);
		}

		template <typename Walk>
		void walk_duck(Walk& walk, SndDuck& duck)
		{
			for (const auto field : {&SndDuck::unknown30, &SndDuck::unknown38, &SndDuck::unknown40,
				&SndDuck::unknown48, &SndDuck::unknown50, &SndDuck::unknown58})
			{
				walk.array(duck.*field, 0x80, 31);
			}
			walk.array(duck.unknown60, 0x80, 0);
		}

		template <typename Walk>
		void walk_unknown138(Walk& walk, SndBankUnknown138& data)
		{
			if (const auto entries = walk.array(data.entries, data.entryCount, 7))
			{
				for (auto i = 0u; i < data.entryCount; i++)
				{
					walk.array(entries[i].unknown8, entries[i].unknown8Count, 7);
					walk.array(entries[i].unknown10, entries[i].unknown10Count, 7);
					walk.array(entries[i].unknown18, entries[i].unknown18Count, 7);
					walk.array(entries[i].unknown20, entries[i].unknown10Count, 0);
				}
			}
		}

		template <typename Walk>
		void walk_stream_info(Walk& walk, SndBankStreamInfo& info)
		{
			walk.string(info.unknown8);
			if (const auto entries = walk.array(info.entries, info.entryCount, 7))
			{
				for (auto i = 0u; i < info.entryCount; i++)
				{
					auto& entry = entries[i];
					walk.array(entry.unknown8, entry.unknown8Size, 0);
					if (const auto data = walk.array(entry.data, entry.dataCount, 15))
					{
						for (auto j = 0; j < entry.dataCount; j++)
						{
							walk.array(data[j].data, data[j].dataSize, 0);
						}
					}
					walk.array(entry.unknown28, entry.unknown28Size, 0);
				}
			}

			walk_snd_stream_assets(walk, info.assets);

			for (const auto curve : {&SndBankStreamInfo::unknown58, &SndBankStreamInfo::unknown80,
				&SndBankStreamInfo::unknownA0, &SndBankStreamInfo::unknownC8, &SndBankStreamInfo::unknownD8})
			{
				walk_curve(walk, info.*curve);
			}
		}
	}

	template <typename Walk>
	void sound_bank::walk(Walk walk, SndBank& asset)
	{
		walk.string(asset.unknown8);
		walk.string(asset.unknown10);
		walk.string(asset.unknown18);
		if (const auto lists = walk.array(asset.alias, asset.aliasCount, 7))
		{
			for (auto i = 0u; i < asset.aliasCount; i++)
			{
				walk_alias_list(walk, lists[i]);
			}
		}
		walk.array(asset.aliasIndex, asset.aliasCount, 1);
		walk_tables(walk, asset.tables);

		if (const auto ducks = walk.array(asset.ducks, asset.duckCount, 7))
		{
			for (auto i = 0u; i < asset.duckCount; i++)
			{
				walk_duck(walk, ducks[i]);
			}
		}

		if (const auto entries = walk.array(asset.unknown138, asset.unknown138Count, 7))
		{
			for (auto i = 0u; i < asset.unknown138Count; i++)
			{
				walk_unknown138(walk, entries[i]);
			}
		}

		if (const auto entries = walk.array(asset.unknown148, asset.unknown148Count, 7))
		{
			for (auto i = 0u; i < asset.unknown148Count; i++)
			{
				walk.string(entries[i].unknown8);
				walk.string(entries[i].unknown18);
			}
		}

		walk_asset_array(walk, ASSET_TYPE_SNDASSET, asset.assets, asset.assetCount);
		if (const auto info = walk.array(asset.streamInfo, 1, 7))
		{
			walk_stream_info(walk, *info);
		}
	}

	template <typename Walk>
	void sound_bank_transient::walk(Walk walk, SndBankTransient& asset)
	{
		sound_bank::walk(walk, asset);
	}

	template <typename Walk>
	void snd_modifier::walk(Walk walk, SndModifier& asset)
	{
		walk_curve(walk, asset.curve);
	}

	template <typename Walk>
	void sfx_package::walk(Walk walk, WeaponSFXPackage& asset)
	{
		if (const auto sounds = walk.array(asset.sounds, 1, 7))
		{
			walk.string(sounds->name);
		}
		walk.asset(ASSET_TYPE_SFX_PACKAGE, asset.unknown10);
		walk.asset(ASSET_TYPE_SFX_PACKAGE, asset.unknown18);
		if (const auto reactive = walk.array(asset.reactiveAudio, 1, 7))
		{
			for (auto& package : reactive->unknown0)
			{
				walk.asset(ASSET_TYPE_REACTIVEAUDIOPACKAGE, package);
			}
			for (auto& package : reactive->unknown70)
			{
				walk.asset(ASSET_TYPE_REACTIVEAUDIOPACKAGE, package);
			}
		}
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown28);
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown30);
		walk.string(asset.unknown50);
		walk.string(asset.unknown58);
		walk.string(asset.unknown60);
		walk.string(asset.unknownA8);
		walk.string(asset.unknownB0);
		walk.asset(ASSET_TYPE_REACTIVEAUDIOPARAMS, asset.unknown108);
		walk.asset(ASSET_TYPE_REACTIVEAUDIOPARAMS, asset.unknown110);
	}

	template <typename Walk>
	void sound_bank_list::walk(Walk walk, SoundBankListDef& asset)
	{
		walk.array(asset.soundBankNames, asset.soundBankCount, 7);
	}

	template <typename Walk>
	void sound_event::walk(Walk, SoundEvent&)
	{
	}

	template class walked_asset<sound_bank, SndBank, ASSET_TYPE_SOUND_BANK>;
	template class walked_asset<sound_bank_transient, SndBankTransient, ASSET_TYPE_SOUND_BANK_TRANSIENT>;
	template class walked_asset<snd_modifier, SndModifier, ASSET_TYPE_SNDMODIFIER>;
	template class walked_asset<sound_bank_list, SoundBankListDef, ASSET_TYPE_SOUND_BANK_LIST>;
	template class walked_asset<sfx_package, WeaponSFXPackage, ASSET_TYPE_SFX_PACKAGE>;
	template class walked_asset<sound_event, SoundEvent, ASSET_TYPE_SOUNDEVENT>;
}
