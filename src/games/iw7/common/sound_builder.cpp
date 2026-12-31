#include <std_include.hpp>
#include "iw7.hpp"
#include "sound.hpp"
#include "sound_builder.hpp"

#include <span>
#include <unordered_set>

namespace zonetool::iw7
{
	namespace sound_builder
	{
		namespace
		{
			using zone_name_t = const char* ZoneDef::*;

			ZoneDef make_empty_zone()
			{
				ZoneDef zone{};
				zone.reverbIndex = -1;
				zone.startOcclusionIndex = -1;
				zone.startFilterIndex = -1;
				zone.startMixIndex = -1;
				zone.startAdsrZoneIndex = -1;
				zone.startNPCAdsrZoneIndex = -1;
				zone.ambientDefIndex = -1;
				zone.unkIndex = -1;
				zone.startFullOccIndex = -1;
				zone.startPlayerBreathStateIndex = -1;
				return zone;
			}

			const ZoneDef* find_zone(const std::span<const ZoneDef> zones, const std::string& value, const zone_name_t field)
			{
				const auto zone = std::ranges::find_if(zones, [&](const ZoneDef& entry)
				{
					return entry.*field && entry.*field == value;
				});
				return zone == zones.end() ? nullptr : &*zone;
			}

			const ZoneDef* find_setting(const std::span<const ZoneDef> zones, const zone_settings& settings, const std::string& value, const zone_name_t field)
			{
				const auto* zone = value.empty() ? nullptr : find_zone(zones, value, field);
				if (!zone && !value.empty())
				{
					ZONETOOL_WARNING("Sound zone \"%s\": IW7 has no setting \"%s\"", settings.name.data(), value.data());
				}

				return zone;
			}

			std::vector<ZoneDef> get_shared_zones(const SndBank* bank)
			{
				std::unordered_set<std::string_view> map_aliases;
				for (auto i = 0u; i < bank->aliasCount; i++)
				{
					map_aliases.emplace(bank->alias[i].aliasName);
				}

				std::vector<ZoneDef> zones;
				for (const auto& zone : std::span(bank->soundTable.zones, bank->soundTable.zoneCount))
				{
					if (!zone.ambientStream || !map_aliases.contains(zone.ambientStream))
					{
						zones.push_back(zone);
					}
				}

				return zones;
			}

			std::optional<short> find_reverb(const std::vector<ReverbDef>& reverbs, const std::string& name)
			{
				const auto reverb = std::ranges::find(reverbs, snd_hash_name(name.data()), &ReverbDef::id);
				return reverb == reverbs.end() ? std::nullopt : std::optional(static_cast<short>(reverb - reverbs.begin()));
			}

			std::vector<ReverbDef> convert_reverbs(const SndBank& bank, const table_settings& settings)
			{
				std::vector<ReverbDef> reverbs(bank.soundTable.reverbs, bank.soundTable.reverbs + bank.soundTable.reverbCount);
				const std::span room_types(bank.sendEffects, bank.sendEffectCount);
				for (const auto& reverb : settings.reverbs)
				{
					const auto is_used = std::ranges::find(settings.zones, reverb.name, &zone_settings::reverb) != settings.zones.end();
					const auto room_type = snd_hash_name(reverb.room_type.data());
					if (!is_used || find_reverb(reverbs, reverb.name) || std::ranges::find(room_types, room_type, &SndSendEffectParams::id) == room_types.end())
					{
						continue;
					}

					auto& entry = reverbs.emplace_back();
					entry.id = snd_hash_name(reverb.name.data());
					entry.roomTypeId = room_type;
					strncpy_s(entry.roomType, reverb.room_type.data(), _TRUNCATE);
					entry.dryLevel = reverb.dry_level;
					entry.wetLevel = reverb.wet_level;
					entry.fadeTime = reverb.fade_time;
				}

				return reverbs;
			}

			ZoneDef convert_zone(const zone_settings& settings, const std::span<const ZoneDef> stock_zones, const std::vector<ReverbDef>& reverbs)
			{
				const auto* base = find_zone(stock_zones, settings.reverb, &ZoneDef::zoneName);
				base = base ? base : find_zone(stock_zones, "default", &ZoneDef::zoneName);

				auto zone = base ? *base : make_empty_zone();
				zone.zoneName = settings.name.data();
				zone.ambientStream = settings.ambience.empty() ? nullptr : settings.ambience.data();

				if (const auto reverb = find_reverb(reverbs, settings.reverb))
				{
					zone.reverbName = settings.reverb.data();
					zone.reverbIndex = *reverb;
				}
				else if (!settings.reverb.empty())
				{
					ZONETOOL_WARNING("Sound zone \"%s\": IW7 has no reverb \"%s\"", settings.name.data(), settings.reverb.data());
				}

				if (const auto* source = find_setting(stock_zones, settings, settings.filter, &ZoneDef::filterName))
				{
					zone.filterName = source->filterName;
					zone.startFilterIndex = source->startFilterIndex;
					zone.numFilter = source->numFilter;
				}

				if (const auto* source = find_setting(stock_zones, settings, settings.occlusion, &ZoneDef::occlusionName))
				{
					zone.occlusionName = source->occlusionName;
					zone.startOcclusionIndex = source->startOcclusionIndex;
					zone.numOcclusion = source->numOcclusion;
				}

				if (const auto* source = find_setting(stock_zones, settings, settings.mix, &ZoneDef::mixName))
				{
					zone.mixName = source->mixName;
					zone.startMixIndex = source->startMixIndex;
					zone.numMix = source->numMix;
				}

				const auto* adsr = find_setting(stock_zones, settings, settings.player_adsr, &ZoneDef::plrAdsrName);
				zone.plrAdsrName = adsr ? adsr->plrAdsrName : nullptr;
				zone.startAdsrZoneIndex = adsr ? adsr->startAdsrZoneIndex : -1;
				zone.numAdsrZone = adsr ? adsr->numAdsrZone : 0;

				if (!settings.ambient_def.empty())
				{
					ZONETOOL_WARNING("Sound zone \"%s\": random ambient sounds \"%s\" are not converted", settings.name.data(), settings.ambient_def.data());
				}

				return zone;
			}
		}

		SndAlias make_alias(const char* name)
		{
			SndAlias alias{};
			alias.aliasName = name;
			alias.volumeFalloffCurveIndex = static_cast<unsigned char>(*find_index("default", vf_curves_s));
			alias.lpfCurveIndex = static_cast<unsigned char>(*find_index("default", lpf_curves_s));
			alias.hpfCurveIndex = static_cast<unsigned char>(*find_index("default", hpf_curves_s));
			alias.reverbSendCurveIndex = static_cast<unsigned char>(*find_index("default", rvb_curves_s));
			alias.speakerMapIndex = static_cast<unsigned char>(*find_index("default", speaker_maps_s));
			alias.occlusionShapeIndex = static_cast<unsigned char>(*find_index("default", occlusion_shapes_s));
			alias.dopplerPresetIndex = 0xFF;
			alias.reverbMultiplier = 1.0f;
			alias.farReverbMultiplier = 1.0f;
			alias.smartPanAttenuation2d = 1.0f;
			alias.flags.ignoreDistanceCheck = true;
			return alias;
		}

		void dump_flac(const std::string& name, const std::string& data)
		{
			filesystem::file file(sound_path_assets + name + ".flac");
			file.open("wb");
			file.write(data);
			file.close();
		}

		void dump_bank(const std::string& map, const std::vector<SndAliasList>& aliases, const table_settings& settings,
			const level_builder::stock_map& stock_map)
		{
			const auto name = map + ".all";
			const auto* stock_bank = stock_map.find<SndBank>(ASSET_TYPE_SOUND_BANK);

			auto bank = stock_bank ? *stock_bank : SndBank{};
			const auto stock_zones = stock_bank ? get_shared_zones(&bank) : std::vector<ZoneDef>{};
			if (!stock_bank)
			{
				ZONETOOL_WARNING("Sound bank \"%s\" gets no reverbs and no occlusion", name.data());
			}

			bank.name = name.data();
			bank.zone = map.data();
			bank.gameLanguage = "all";
			bank.soundLanguage = "all";
			bank.alias = const_cast<SndAliasList*>(aliases.data());
			bank.aliasCount = static_cast<unsigned int>(aliases.size());
			bank.duckCount = 0;
			bank.musicSetCount = 0;

			auto reverbs = convert_reverbs(bank, settings);
			auto zones = stock_zones;
			for (const auto& zone : settings.zones)
			{
				std::erase_if(zones, [&](const ZoneDef& entry) { return entry.zoneName == zone.name; });
				zones.push_back(convert_zone(zone, stock_zones, reverbs));
			}

			bank.soundTable.reverbs = reverbs.data();
			bank.soundTable.reverbCount = static_cast<unsigned int>(reverbs.size());
			bank.soundTable.zones = zones.data();
			bank.soundTable.zoneCount = static_cast<unsigned int>(zones.size());
			sound_bank::dump_data(&bank);
		}
	}
}
