#include <std_include.hpp>

#include "../include.hpp"
#include "sound.hpp"

namespace zonetool::iw9::converter::jup::sound
{
	namespace
	{
		namespace target = zonetool::jup;

		constexpr unsigned char IW9_SND_FORMAT_OPUS = 15;
		constexpr unsigned char JUP_SND_FORMAT_OPUS = 5;

		constexpr unsigned char volmod_map[86] = {
			0, 1, 2, 3, 5, 6, 7, 8, 9, 11, 12, 14, 15, 17, 18, 19,
			20, 21, 22, 23, 24, 25, 26, 27, 29, 30, 33, 34, 35, 36, 37, 38,
			39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 50, 51, 52, 53, 54, 55,
			56, 57, 58, 59, 60, 61, 62, 64, 65, 66, 67, 67, 68, 68, 69, 70,
			71, 72, 73, 74, 79, 83, 84, 86, 87, 88, 89, 91, 92, 93, 94, 95,
			96, 97, 124, 125, 126, 128,
		};

		std::uint64_t fnv64_unmasked(const char* str)
		{
			if (!str || !*str)
			{
				return 0;
			}

			std::uint64_t hash = 0xCBF29CE484222325ULL;
			for (const auto* p = reinterpret_cast<const unsigned char*>(str); *p; p++)
			{
				const auto c = (*p >= 'A' && *p <= 'Z') ? static_cast<unsigned char>(*p + 32) : *p;
				hash ^= c;
				hash *= 0x100000001B3ULL;
			}
			return hash;
		}

		unsigned char remap_ent_channel(const unsigned char ec)
		{
			if (ec == 106)
			{
				return 110;
			}
			if (ec >= 98 && ec <= 220)
			{
				return static_cast<unsigned char>(ec + 12);
			}
			if (ec >= 221 && ec <= 237)
			{
				return static_cast<unsigned char>(ec + 14);
			}
			return ec;
		}

		unsigned char remap_tail7(const unsigned char v)
		{
			if (v >= 7 && v <= 39)
			{
				return static_cast<unsigned char>(v + 1);
			}
			if (v >= 40 && v <= 120)
			{
				return static_cast<unsigned char>(v + 2);
			}
			return v;
		}

		unsigned char remap_volmod(const unsigned char v)
		{
			return v < std::size(volmod_map) ? volmod_map[v] : v;
		}

		target::SndAsset* make_snd_asset_ref(const SndAsset* src, utils::memory::allocator& allocator)
		{
			if (!src)
			{
				return nullptr;
			}

			auto* dst = allocator.allocate<target::SndAsset>();
			dst->name.value = src->name.value;
			return dst;
		}

		target::SndModifier* make_snd_modifier_ref(const SndModifier* src, utils::memory::allocator& allocator)
		{
			if (!src)
			{
				return nullptr;
			}

			auto* dst = allocator.allocate<target::SndModifier>();
			dst->name.value = src->name.value;
			return dst;
		}

		const target::XHash default_reverb_preset{ 0x5C949DDF87763BA7 }; // sub_7FF747F4E760

		target::SndReverbPreset* make_default_reverb_preset_ref(utils::memory::allocator& allocator)
		{
			auto* dst = allocator.allocate<target::SndReverbPreset>();
			dst->name = default_reverb_preset;
			return dst;
		}

		target::SndAliasModifiers* convert_modifiers(const SndAliasModifiers* src, utils::memory::allocator& allocator)
		{
			if (!src)
			{
				return nullptr;
			}

			auto* dst = allocator.allocate<target::SndAliasModifiers>();
			std::memcpy(dst->unknown0, src->unknown0, sizeof(dst->unknown0));
			dst->reverbPreset = make_default_reverb_preset_ref(allocator);
			std::memcpy(dst->unknown10, src->unknown0 + 8, sizeof(dst->unknown10));
			dst->modifier = make_snd_modifier_ref(src->modifier, allocator);

			std::memcpy(dst->flagsBytes, src->flagsBytes, sizeof(dst->flagsBytes));
			if (dst->flagsBytes[0] >= 61)
			{
				dst->flagsBytes[0] = static_cast<unsigned char>(dst->flagsBytes[0] + 2);
			}

			static_assert(offsetof(target::SndAliasModifiers, unknownBC) - offsetof(target::SndAliasModifiers, distMin)
				== offsetof(SndAliasModifiers, loopFadeMsec) - offsetof(SndAliasModifiers, distMin));
			std::memcpy(&dst->distMin, &src->distMin,
				offsetof(SndAliasModifiers, loopFadeMsec) - offsetof(SndAliasModifiers, distMin));

			dst->unknownBC = static_cast<float>(src->unknownAC);
			dst->unknownC0 = 0.0f;
			dst->unknownC4 = 1.0f;
			dst->unknownC8 = 0.0f;
			dst->fadeMsec = 0;
			dst->loopFadeMsec = src->loopFadeMsec;
			dst->maxDurationDsec = src->maxDurationDsec;

			std::memcpy(dst->tailBytes, src->tailBytes, sizeof(dst->tailBytes));
			const auto ec = remap_ent_channel(src->tailBytes[0]);
			dst->tailBytes[0] = ec;
			dst->tailBytes[1] = ec;
			dst->tailBytes[7] = remap_tail7(src->tailBytes[7]);
			dst->tailBytes[16] = remap_volmod(src->tailBytes[16]);
			return dst;
		}

		void convert_tables(const SndBankTables& src, target::SndBankTables& dst, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::SndBankTables) == sizeof(SndBankTables));
			std::memcpy(&dst, &src, sizeof(target::SndBankTables));
			if (src.unknownB8 && src.unknownB8Count)
			{
				auto* entries = allocator.allocate_array<target::SndBankEntryE8>(src.unknownB8Count);
				for (auto i = 0u; i < src.unknownB8Count; i++)
				{
					std::memcpy(&entries[i], &src.unknownB8[i], sizeof(target::SndBankEntryE8));
				}
				dst.unknownB8 = entries;
			}
		}

		target::SndBank* convert_bank(const SndBank* src, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::SndAliasList) == sizeof(SndAliasList));
			static_assert(sizeof(target::SndAlias) == sizeof(SndAlias));
			static_assert(sizeof(target::SndBankUnknown138) == sizeof(SndBankUnknown138));
			static_assert(sizeof(target::SndBankUnknown148) == sizeof(SndBankUnknown148));
			static_assert(sizeof(target::SndBankStreamInfo) == sizeof(SndBankStreamInfo));

			auto* dst = allocator.allocate<target::SndBank>();
			dst->name.value = src->name.value;
			dst->unknown8 = fnv64_unmasked(src->unknown8);
			dst->unknown10 = fnv64_unmasked(src->unknown10);
			dst->unknown18 = fnv64_unmasked(src->unknown18);
			dst->aliasCount = src->aliasCount;
			dst->unknown24 = src->unknown24;

			if (src->alias && src->aliasCount)
			{
				dst->alias = allocator.allocate_array<target::SndAliasList>(src->aliasCount);
				for (auto i = 0u; i < src->aliasCount; i++)
				{
					std::memcpy(&dst->alias[i], &src->alias[i], sizeof(target::SndAliasList));
					const auto& src_list = src->alias[i];
					if (src_list.head && src_list.count)
					{
						auto* aliases = allocator.allocate_array<target::SndAlias>(src_list.count);
						for (auto j = 0u; j < src_list.count; j++)
						{
							std::memcpy(&aliases[j], &src_list.head[j], sizeof(target::SndAlias));
							aliases[j].modifiers = convert_modifiers(src_list.head[j].modifiers, allocator);
							aliases[j].asset = make_snd_asset_ref(src_list.head[j].asset, allocator);
						}
						dst->alias[i].head = aliases;
					}
				}
			}

			dst->aliasIndex = src->aliasIndex;
			convert_tables(src->tables, dst->tables, allocator);

			dst->unknown128Count = src->unknown138Count;
			dst->unknown124 = src->unknown134;
			dst->unknown128 = reinterpret_cast<target::SndBankUnknown138*>(src->unknown138);
			dst->unknown138Count = src->unknown148Count;
			dst->unknown134 = src->unknown144;
			dst->unknown138 = reinterpret_cast<target::SndBankUnknown148*>(src->unknown148);
			dst->assetCount = src->assetCount;
			dst->unknown144 = src->unknown154;

			if (src->assets && src->assetCount)
			{
				dst->assets = allocator.allocate_array<target::SndAsset*>(src->assetCount);
				for (auto i = 0u; i < src->assetCount; i++)
				{
					dst->assets[i] = make_snd_asset_ref(src->assets[i], allocator);
				}
			}

			dst->unknown150 = src->unknown160;
			dst->streamInfo = reinterpret_cast<target::SndBankStreamInfo*>(src->streamInfo);
			std::memcpy(dst->unknown160, src->unknown170, sizeof(dst->unknown160));
			return dst;
		}
	}

	void dump(SndAsset* asset)
	{
		static_assert(sizeof(target::SndAsset) == sizeof(SndAsset));
		target::SndAsset converted{};
		std::memcpy(&converted, asset, sizeof(target::SndAsset));
		if (converted.format == IW9_SND_FORMAT_OPUS)
		{
			converted.format = JUP_SND_FORMAT_OPUS;
		}
		else if (converted.format != 2 && converted.format != 3 && converted.format != 5)
		{
			ZONETOOL_WARNING("sndasset \"%s\": unsupported JUP format %u",
				target::asset_name_string(converted.name).data(), converted.format);
		}

		target::snd_asset::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_SNDASSET), target::asset_name_string(converted.name));
	}

	void dump(SndBank* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert_bank(asset, allocator);
		target::sound_bank::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_REVERBPRESET), ","s + target::xhash_name(default_reverb_preset));
		add_csv_row(target::type_to_string(target::ASSET_TYPE_SOUND_BANK), target::asset_name_string(converted->name));
	}

	void dump(SndBankTransient* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = static_cast<target::SndBankTransient*>(convert_bank(asset, allocator));
		target::sound_bank_transient::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_REVERBPRESET), ","s + target::xhash_name(default_reverb_preset));
		add_csv_row(target::type_to_string(target::ASSET_TYPE_SOUND_BANK_TRANSIENT), target::asset_name_string(converted->name));
	}
}
