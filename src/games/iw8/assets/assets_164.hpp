#pragma once

#include "../iw8.hpp"

namespace zonetool::iw8
{
	class trigger_effect
	{
	public:
		static void read(zone_reader& reader, TriggerEffect_164* asset)
		{
			reader.push_stream(XFILE_BLOCK_VIRTUAL);
			reader.read_string(asset->name);
			reader.read_string(asset->sound.name);
			reader.pop_stream();
		}
	};

	class weapon_trigger
	{
	public:
		static void read(zone_reader& reader, WeaponTrigger_164* asset)
		{
			reader.push_stream(XFILE_BLOCK_VIRTUAL);
			reader.read_string(asset->name);
			reader.read_asset(ASSET_TYPE_RUMBLE, asset->rumbleA);
			reader.read_asset(ASSET_TYPE_RUMBLE, asset->rumbleB);
			reader.pop_stream();
		}
	};

	class dwi_data
	{
	public:
		static void read(zone_reader& reader, DWIData_164* asset)
		{
			reader.push_stream(XFILE_BLOCK_VIRTUAL);
			reader.read_string(asset->name);

			reader.read_stream(asset->sub1.arrayA, 3, 0x1C, asset->sub1.countA);
			reader.read_array(asset->sub1.arrayB, 3, asset->sub1.countB);
			reader.read_array(asset->sub1.arrayC, 3, asset->sub1.countC);
			reader.read_array(asset->sub1.arrayD, 3, asset->sub1.countD);

			if (const auto entries = reader.read_array(asset->sub2.arrayA, 7, asset->sub2.countA))
			{
				for (auto i = 0u; i < asset->sub2.countA; i++)
				{
					reader.read_stream(entries[i].items, 1, 6, entries[i].count);
				}
			}
			reader.read_array(asset->sub2.arrayB, 3, asset->sub2.countB);
			reader.read_array(asset->sub2.arrayC, 3, asset->sub2.countC);
			reader.read_array(asset->sub2.arrayD, 3, asset->sub2.countD);

			reader.pop_stream();
		}
	};

	class addon_map_ents
	{
	public:
		static void read(zone_reader& reader, AddonMapEnts_164* asset)
		{
			reader.push_stream(XFILE_BLOCK_VIRTUAL);
			reader.read_string(asset->name);
			reader.read_array(asset->entityString, 0, asset->numEntityChars);
			reader.read_array(asset->trigger.models, 3, asset->trigger.count);
			reader.read_array(asset->trigger.hulls, 3, asset->trigger.hullCount);
			reader.read_array(asset->trigger.slabs, 3, asset->trigger.slabCount);
			reader.read_array(asset->havokEntsShapeData, 15, asset->havokEntsShapeDataSize);
			if (const auto cmodels = reader.read_array(asset->cmodels, 7, asset->numSubModels))
			{
				for (auto i = 0u; i < asset->numSubModels; i++)
				{
					reader.read_asset(ASSET_TYPE_PHYSICSASSET, cmodels[i].physicsAsset);
				}
			}
			reader.read_array(asset->models, 3, asset->numSubModels);
			reader.pop_stream();
		}
	};

	class player_anim_script
	{
	public:
		static void read(zone_reader& reader, PlayerAnimScript_164* asset)
		{
			struct Item30
			{
				scr_string_t a;
				scr_string_t b;
				scr_string_t c;
				char pad[0x64];
			}; assert_sizeof(Item30, 0x70);

			struct Item38
			{
				unsigned int __unk0;
				unsigned int countA;
				unsigned int countB;
				unsigned int __padC;
				unsigned int* arrA;
				unsigned int* arrB;
			}; assert_sizeof(Item38, 0x20);

			struct Item48
			{
				unsigned int countA;
				unsigned int countB;
				char* arrA;
				char* arrB;
			}; assert_sizeof(Item48, 0x18);

			struct Item60
			{
				unsigned int count;
				unsigned int __pad4;
				short* arr;
			}; assert_sizeof(Item60, 0x10);

			const auto read_item38 = [&](char*& field, const std::size_t count)
			{
				auto* ptr = reinterpret_cast<Item38*>(field);
				if (const auto items = reader.read_array(ptr, 7, count))
				{
					for (std::size_t i = 0; i < count; i++)
					{
						reader.read_array(items[i].arrA, 3, items[i].countA);
						reader.read_array(items[i].arrB, 3, items[i].countB);
					}
				}
				field = reinterpret_cast<char*>(ptr);
			};

			reader.push_stream(XFILE_BLOCK_VIRTUAL);
			reader.read_string(asset->name);

			auto* p30 = reinterpret_cast<Item30*>(asset->items30);
			if (const auto items = reader.read_array(p30, 7, asset->count08))
			{
				for (auto i = 0u; i < asset->count08; i++)
				{
					reader.read_script_string(items[i].a);
					reader.read_script_string(items[i].b);
					reader.read_script_string(items[i].c);
				}
			}
			asset->items30 = reinterpret_cast<char*>(p30);

			read_item38(asset->items38, 0x80);
			read_item38(asset->items40, 0x5C);

			auto* p48 = reinterpret_cast<Item48*>(asset->items48);
			if (const auto items = reader.read_array(p48, 7, asset->count0C))
			{
				for (auto i = 0u; i < asset->count0C; i++)
				{
					reader.read_stream(items[i].arrA, 3, 0x2C, items[i].countA);
					reader.read_stream(items[i].arrB, 1, 6, items[i].countB);
				}
			}
			asset->items48 = reinterpret_cast<char*>(p48);

			reader.read_stream(asset->items50, 3, 12, asset->count10);
			reader.read_stream(asset->items58, 1, 4, asset->count14);

			auto* p60 = reinterpret_cast<Item60*>(asset->items60);
			if (const auto items = reader.read_array(p60, 7, asset->count18))
			{
				for (auto i = 0u; i < asset->count18; i++)
				{
					reader.read_array(items[i].arr, 1, items[i].count);
				}
			}
			asset->items60 = reinterpret_cast<char*>(p60);

			reader.read_stream(asset->items68, 1, 16, asset->count1C);
			reader.read_stream(asset->items70, 1, 4, asset->count20);
			reader.read_array(asset->items78, 1, asset->count08);
			reader.read_array(asset->items80, 1, asset->count24);
			reader.read_array(asset->items88, 1, asset->count08);
			reader.read_array(asset->items90, 1, asset->count28);
			reader.read_asset_array(ASSET_TYPE_XANIMPARTS, asset->anims98, asset->animCountA0);
			reader.pop_stream();
		}
	};
}
