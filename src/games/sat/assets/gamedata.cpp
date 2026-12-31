#include <std_include.hpp>
#include "gamedata.hpp"
#include "rawfile.hpp"

namespace zonetool::sat
{
	namespace
	{
		template <typename Walk, std::size_t Count>
		void walk_images(Walk& walk, GfxImage* (&images)[Count])
		{
			for (auto& image : images)
			{
				walk.asset(ASSET_TYPE_IMAGE, image);
			}
		}

		template <typename Walk>
		void walk_objective_group(Walk& walk, ObjectiveDataGroup& group)
		{
			if (const auto icons = walk.array(group.icons, group.numIcons, 7))
			{
				for (auto i = 0u; i < group.numIcons; i++)
				{
					walk.string(icons[i].unknown0);
					walk.asset(ASSET_TYPE_IMAGE, icons[i].image);
				}
			}
			walk.array(group.unknown8, group.numUnknown8, 7);
		}

		template <typename Walk>
		void walk_equipment_sfx_group(Walk& walk, EquipmentSfxGroup& group, const unsigned int num_records)
		{
			if (const auto sounds = walk.shared_array(group.sounds, group.numSounds, 7))
			{
				for (auto i = 0u; i < group.numSounds; i++)
				{
					walk.string(sounds[i].name);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, sounds[i].unknown8);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, sounds[i].unknown10);
				}
			}

			if (const auto pairs = walk.shared_array(group.pairs, group.numSounds, 7))
			{
				for (auto i = 0u; i < group.numSounds; i++)
				{
					walk.shared_array(pairs[i].unknown0, num_records, 7);
					walk.shared_array(pairs[i].unknown8, num_records, 7);
				}
			}

			walk.shared_array(group.unknown8, group.numSounds, 7);
			walk.shared_array(group.unknown10, group.numSounds, 7);
			walk.shared_array(group.unknown18, group.numSounds, 7);
			walk.shared_array(group.unknown20, group.numSounds, 7);
			walk.shared_array(group.unknown28, group.numSounds, 7);
			walk.shared_array(group.unknown30, group.numSounds, 7);
			walk.shared_array(group.unknown38, group.numSounds, 7);
			walk.shared_array(group.unknown40, group.numSounds, 7);
			walk.shared_array(group.unknown48, group.numSounds, 7);
			if (const auto lists = walk.shared_array(group.unknown58, group.numUnknown58, 7))
			{
				for (auto i = 0u; i < group.numUnknown58; i++)
				{
					walk.shared_array(lists[i].records, lists[i].count, 7);
				}
			}
		}

		template <typename Walk>
		void walk_storage_file_entries(Walk& walk, StorageFileEntry**& field, const int count)
		{
			if (const auto entries = walk.shared_array(field, count, 7))
			{
				for (auto i = 0; i < count; i++)
				{
					if (const auto entry = walk.shared_array(entries[i], 1, 7))
					{
						walk.string(entry->unknown8);
						walk.string(entry->unknown10);
					}
				}
			}
		}

		template <typename Walk>
		void walk_map_spawn_settings(Walk& walk, MapInfoSpawnSettingsList& list)
		{
			if (const auto settings = walk.array(list.settings, list.count, 7))
			{
				for (auto i = 0ull; i < list.count; i++)
				{
					walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, settings[i].settings);
				}
			}
		}

		template <typename Walk>
		void walk_water_buoyancy_entries(Walk& walk, WaterBuoyancyEntry*& field, const unsigned int count)
		{
			if (const auto entries = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.string(entries[i].unknown8);
					walk.asset(ASSET_TYPE_VFX, entries[i].vfx);
				}
			}
		}
	}

	template <typename Walk>
	void weapon_accuracy::walk(Walk walk, WeaponAccuracy& asset)
	{
		walk.array(asset.entries, asset.numEntries, 3);
	}

	template class walked_asset<weapon_accuracy, WeaponAccuracy, ASSET_TYPE_WEAPONACCURACY>;

	template <typename Walk>
	void weapon_trigger::walk(Walk walk, WeaponTrigger& asset)
	{
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknown8);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknown10);
	}

	template class walked_asset<weapon_trigger, WeaponTrigger, ASSET_TYPE_WEAPONTRIGGER>;

	template <typename Walk>
	void codcaster_data::walk(Walk walk, CodcasterData& asset)
	{
		if (const auto entries = walk.array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0u; i < asset.numEntries; i++)
			{
				walk.string(entries[i].unknown0);
				walk.string(entries[i].unknown8);
			}
		}
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown38);
	}

	template class walked_asset<codcaster_data, CodcasterData, ASSET_TYPE_CODCASTERDATA>;

	template <typename Walk>
	void light_state::walk(Walk walk, LightState& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.image);
		walk.asset(ASSET_TYPE_VFX, asset.vfx);
		walk.asset(ASSET_TYPE_MATERIAL, asset.material0);
		walk.asset(ASSET_TYPE_MATERIAL, asset.material1);
		walk.asset(ASSET_TYPE_IMAGE, asset.image0);
		walk.asset(ASSET_TYPE_IMAGE, asset.image1);
		walk.shared_array(asset.unknownD0, asset.unknownD0Count, 7);
		walk.array(asset.unknownD8, asset.unknownD8Count, 7);
		walk.string(asset.unknownE0);
	}

	template class walked_asset<light_state, LightState, ASSET_TYPE_LIGHTSTATE>;

	template <typename Walk>
	void ai_interaction::walk(Walk walk, AIInteraction& asset)
	{
		walk.script_string(asset.unknown10);
		for (auto& list : asset.unknown28)
		{
			walk.script_strings(list.strings, list.count);
		}

		if (const auto entries = walk.array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0; i < asset.numEntries; i++)
			{
				auto& anims = entries[i].anims;
				walk.script_string(entries[i].unknown0);
				walk.script_string(entries[i].unknown4);
				walk.script_string(entries[i].unknown8);
				walk.asset(ASSET_TYPE_AI_ASM, anims.unknown0);
				walk_asset_array(walk, ASSET_TYPE_XANIMSET, anims.animsets, anims.numAnimsets);
				for (auto& string : anims.unknown14)
				{
					walk.script_string(string);
				}
			}
		}

		if (const auto entries = walk.array(asset.unknown80, asset.numUnknown80, 7))
		{
			for (auto i = 0; i < asset.numUnknown80; i++)
			{
				for (auto& string : entries[i].unknown0)
				{
					walk.script_string(string);
				}

				if (const auto pairs = walk.array(entries[i].pairs, entries[i].numPairs, 3))
				{
					for (auto j = 0; j < entries[i].numPairs; j++)
					{
						walk.script_string(pairs[j].unknown0);
						walk.script_string(pairs[j].unknown4);
					}
				}
			}
		}

		walk.asset(ASSET_TYPE_BEHAVIORSEQUENCER, asset.behaviorSequencer);
		walk_bundle_data(walk, asset.bundleData);
	}

	template class walked_asset<ai_interaction, AIInteraction, ASSET_TYPE_AI_INTERACTION>;

	template <typename Walk>
	void objective_data::walk(Walk walk, ObjectiveData& asset)
	{
		walk_bundle_data(walk, asset.data);
		walk.string(asset.unknown28);
		if (const auto groups = walk.array(asset.groups, asset.numGroups, 7))
		{
			for (auto i = 0u; i < asset.numGroups; i++)
			{
				walk_objective_group(walk, groups[i]);
			}
		}
		walk_objective_group(walk, asset.group);
	}

	template class walked_asset<objective_data, ObjectiveData, ASSET_TYPE_OBJECTIVEDATA>;

	template <typename Walk>
	void font::walk(Walk walk, Font& asset)
	{
		walk.array(asset.unknown28, asset.numUnknown28, 1);
		walk.shared_array(asset.unknown48, asset.numUnknown48 + 1, 0);
		walk.array(asset.unknown40, asset.numUnknown40 + 1, 0);
	}

	template class walked_asset<font, Font, ASSET_TYPE_FONT>;

	template <typename Walk>
	void motion_matching_features::walk(Walk walk, MotionMatchingFeatures& asset)
	{
		walk.array(asset.features, asset.numFeatures, 3);
	}

	template class walked_asset<motion_matching_features, MotionMatchingFeatures, ASSET_TYPE_MOTIONMATCHINGFEATURES>;

	template <typename Walk>
	void motion_matching_set::walk(Walk walk, MotionMatchingSet& asset)
	{
		walk.asset(ASSET_TYPE_MOTIONMATCHINGFEATURES, asset.features);
		walk.array(asset.unknown20, asset.unknown20Size, 0);
		walk_asset_array(walk, ASSET_TYPE_XANIMPARTS, asset.anims, asset.numAnims);
	}

	template class walked_asset<motion_matching_set, MotionMatchingSet, ASSET_TYPE_MOTIONMATCHINGSET>;

	template <typename Walk>
	void game_type_stat_data::walk(Walk walk, GameTypeStatData& asset)
	{
		if (const auto entries = walk.array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0u; i < asset.numEntries; i++)
			{
				walk.string(entries[i].unknown10);
				walk.string(entries[i].unknown18);
			}
		}
	}

	template class walked_asset<game_type_stat_data, GameTypeStatData, ASSET_TYPE_GAMETYPESTATDATA>;

	template <typename Walk>
	void font_icon::walk(Walk walk, FontIcon& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown18);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown40);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown48);
	}

	template class walked_asset<font_icon, FontIcon, ASSET_TYPE_FONTICON>;

	template <typename Walk>
	void callout_marker_ping_wheel::walk(Walk walk, CalloutMarkerPingWheel& asset)
	{
		for (auto& ping : asset.pings)
		{
			walk.asset(ASSET_TYPE_CALLOUTMARKERPING, ping);
		}
	}

	template class walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>;

	template <typename Walk>
	void ziv_art::walk(Walk walk, ZivArt& asset)
	{
		walk.array(asset.unknown8, asset.unknown8Size, 31);
		walk.array(asset.unknown10, asset.numUnknown10, 3);
		walk.array(asset.unknown18, asset.numUnknown18, 3);
		walk.asset(ASSET_TYPE_XMODEL, asset.model);
	}

	template class walked_asset<ziv_art, ZivArt, ASSET_TYPE_ZIVART>;

	template <typename Walk>
	void achievement::walk(Walk walk, Achievement& asset)
	{
		walk.string(asset.unknown18);
		walk.string(asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.image);
	}

	template class walked_asset<achievement, Achievement, ASSET_TYPE_ACHIEVEMENT>;

	template <typename Walk>
	void achievement_list::walk(Walk walk, AchievementList& asset)
	{
		walk.string(asset.unknown8);
		walk.string(asset.unknown10);
		walk_shared_asset_array(walk, ASSET_TYPE_ACHIEVEMENT, asset.achievements, asset.numAchievements);
	}

	template class walked_asset<achievement_list, AchievementList, ASSET_TYPE_ACHIEVEMENTLIST>;

	template <typename Walk>
	void league_play_seasons::walk(Walk walk, LeaguePlaySeasons& asset)
	{
		if (const auto seasons = walk.shared_array(asset.seasons, asset.numSeasons, 7))
		{
			for (auto i = 0; i < asset.numSeasons; i++)
			{
				walk.shared_array(seasons[i].unknown8, seasons[i].numUnknown8, 7);
				walk.array(seasons[i].unknown10, seasons[i].numUnknown10, 7);
			}
		}
		walk.array(asset.unknown10, asset.numUnknown10, 3);
		walk.shared_array(asset.unknown28, asset.numUnknown28, 7);
	}

	template class walked_asset<league_play_seasons, LeaguePlaySeasons, ASSET_TYPE_LEAGUEPLAYSEASONS>;

	template <typename Walk>
	void callout_marker_ping_metadata::walk(Walk walk, CalloutMarkerPingMetadata& asset)
	{
		walk_shared_asset_array(walk, ASSET_TYPE_CALLOUTMARKERPING, asset.pings, asset.numPings);
	}

	template class walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>;

	template <typename Walk>
	void game_mode_def::walk(Walk walk, GameMode& asset)
	{
		walk.asset(ASSET_TYPE_BULLET_PENETRATION, asset.bulletPenetration);
		walk.asset(ASSET_TYPE_SNDBREATHSTATE, asset.breathState);
		walk.asset(ASSET_TYPE_CODCASTERTEAMCUSTOMIZATION, asset.codcasterTeamCustomization);
		walk.asset(ASSET_TYPE_GAMETYPETABLE, asset.gameTypeTable);
		walk.asset(ASSET_TYPE_MAPTABLE, asset.mapTable);
		for (auto& string : asset.unknown48)
		{
			walk.string(string);
		}
		walk.asset(ASSET_TYPE_CURVE, asset.unknown90);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown98);
		walk.asset(ASSET_TYPE_CURVE, asset.unknownA8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknownB8);
		walk.string(asset.unknown118);
		walk.asset(ASSET_TYPE_VFX, asset.unknown160);
	}

	template class walked_asset<game_mode_def, GameMode, ASSET_TYPE_GAMEMODE>;

	template <typename Walk>
	void project::walk(Walk, Project&)
	{
	}

	template class walked_asset<project, Project, ASSET_TYPE_PROJECT>;

	template <typename Walk>
	void project_table::walk(Walk walk, ProjectTable& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_PROJECT, asset.projects, asset.numProjects);
	}

	template class walked_asset<project_table, ProjectTable, ASSET_TYPE_PROJECTTABLE>;

	template <typename Walk>
	void audio_visualizer::walk(Walk walk, AudioVisualizer& asset)
	{
		if (const auto entries = walk.array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0; i < asset.numEntries; i++)
			{
				walk.asset(ASSET_TYPE_IMAGE, entries[i].image);
			}
		}
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<audio_visualizer, AudioVisualizer, ASSET_TYPE_AUDIOVISUALIZER>;

	template <typename Walk>
	void name_plate_settings::walk(Walk walk, NamePlateSettings& asset)
	{
		walk.string(asset.unknown228);
		for (auto& image : asset.images)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<name_plate_settings, NamePlateSettings, ASSET_TYPE_NAMEPLATESETTINGS>;

	template <typename Walk>
	void reactive_audio_params::walk(Walk walk, ReactiveAudioParams& asset)
	{
		walk.array(asset.entries, asset.numEntries, 7);
	}

	template class walked_asset<reactive_audio_params, ReactiveAudioParams, ASSET_TYPE_REACTIVEAUDIOPARAMS>;

	template <typename Walk>
	void impact_sfx_table::walk(Walk walk, ImpactSfxTable& asset)
	{
		for (auto& row : asset.tables)
		{
			for (auto& table : row)
			{
				walk.asset(ASSET_TYPE_MATERIALSFXTABLE, table);
			}
		}
	}

	template class walked_asset<impact_sfx_table, ImpactSfxTable, ASSET_TYPE_IMPACTSFXTABLE>;

	template <typename Walk>
	void snd_table::walk(Walk walk, SndTable& asset)
	{
		if (const auto entries = walk.array(asset.entries, asset.entryCount, 7))
		{
			for (auto i = 0u; i < asset.entryCount; i++)
			{
				auto& entry = entries[i];
				for (auto& ambient : entry.ambients)
				{
					walk.asset(ASSET_TYPE_SNDAMBIENT, ambient);
				}

				walk.asset(ASSET_TYPE_SNDREVERB, entry.reverb);
				walk.asset(ASSET_TYPE_SNDOCCLUSION, entry.occlusion);
				walk.asset(ASSET_TYPE_SNDFILTER, entry.filter);
				walk.asset(ASSET_TYPE_SNDBREATHSTATE, entry.breathState);
				walk.asset(ASSET_TYPE_SNDFULLOCCLUSION, entry.fullOcclusion);
				walk.asset(ASSET_TYPE_SNDZONEWEATHER, entry.zoneWeather);
				walk.asset(ASSET_TYPE_WEAPONSNDREFLECTIONZONE, entry.weaponReflectionZone);
			}
		}
	}

	template class walked_asset<snd_table, SndTable, ASSET_TYPE_SNDTABLE>;

	template <typename Walk>
	void equipment_sfx::walk(Walk walk, EquipmentSfx& asset)
	{
		const auto groups = walk.shared_array(asset.groups, 5, 7);
		if (groups)
		{
			for (auto i = 0; i < 5; i++)
			{
				walk_equipment_sfx_group(walk, groups[i], asset.numRecords18);
			}
		}

		if (const auto names = walk.shared_array(asset.names, asset.numNames, 7))
		{
			for (auto i = 0u; i < asset.numNames; i++)
			{
				walk.string(names[i].name);
			}
		}

		const auto num_indexed = groups ? groups[0].numSounds : 0;
		for (auto& indexed : asset.unknown1D0)
		{
			if (const auto entries = walk.shared_array(indexed, num_indexed, 7))
			{
				for (auto i = 0u; i < num_indexed; i++)
				{
					walk.shared_array(entries[i].unknown0, asset.numNames, 3);
				}
			}
		}

		if (const auto records = walk.shared_array(asset.unknown1C8, asset.numNames, 7))
		{
			for (auto i = 0u; i < asset.numNames; i++)
			{
				walk.shared_array(records[i], asset.numRecords18, 7);
			}
		}

		walk.shared_array(asset.unknown1E8, asset.numRecords18, 7);
		for (auto& list : asset.unknown1F0)
		{
			walk.shared_array(list.records, list.count, 7);
		}
	}

	template class walked_asset<equipment_sfx, EquipmentSfx, ASSET_TYPE_EQUIPMENTSFX>;

	template <typename Walk>
	void shock::walk(Walk, Shock&)
	{
	}

	template class walked_asset<shock, Shock, ASSET_TYPE_SHOCK>;

	template <typename Walk>
	void storage_file::walk(Walk walk, StorageFile& asset)
	{
		for (auto& string : asset.unknown8)
		{
			walk.string(string);
		}
		walk_asset_array(walk, ASSET_TYPE_OBJECTSTOREDDLCONFIG, asset.ddlConfigs, asset.numDdlConfigs);
		walk_storage_file_entries(walk, asset.unknown48, asset.numUnknown48);
		walk_storage_file_entries(walk, asset.unknown58, asset.numUnknown58);
		walk.shared_array(asset.unknown68, asset.numUnknown68, 7);
		walk.string(asset.unknown90);
	}

	template class walked_asset<storage_file, StorageFile, ASSET_TYPE_STORAGEFILE>;

	template <typename Walk>
	void tracker_footstep_fx::walk(Walk walk, TrackerFootstepFx& asset)
	{
		for (auto& vfx : asset.unknown8)
		{
			walk.asset(ASSET_TYPE_VFX, vfx);
		}
	}

	template class walked_asset<tracker_footstep_fx, TrackerFootstepFx, ASSET_TYPE_TRACKERFOOTSTEPFX>;

	template <typename Walk>
	void player_spawn_influencer::walk(Walk walk, PlayerSpawnInfluencer& asset)
	{
		walk_keyed_curve(walk, asset.curve);
	}

	template class walked_asset<player_spawn_influencer, PlayerSpawnInfluencer, ASSET_TYPE_PLAYERSPAWNINFLUENCER>;

	template <typename Walk>
	void map_info::walk(Walk walk, MapInfo& asset)
	{
		for (auto& string : asset.unknown8)
		{
			walk.string(string);
		}
		walk.asset(ASSET_TYPE_IMAGE, asset.image);
		walk.string(asset.unknown40);
		walk.string(asset.unknown48);
		walk_map_spawn_settings(walk, asset.spawnSettings);
		if (const auto lists = walk.array(asset.unknownC0, asset.numUnknownC0, 7))
		{
			for (auto i = 0ull; i < asset.numUnknownC0; i++)
			{
				walk_map_spawn_settings(walk, lists[i]);
			}
		}
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<map_info, MapInfo, ASSET_TYPE_MAPINFO>;

	template <typename Walk>
	void map_table::walk(Walk walk, MapTable& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_MAPINFO, asset.maps, asset.numMaps);
	}

	template class walked_asset<map_table, MapTable, ASSET_TYPE_MAPTABLE>;

	template <typename Walk>
	void game_type::walk(Walk walk, GameType& asset)
	{
		walk.string(asset.unknown8);
		walk.string(asset.unknown10);
		walk.string(asset.unknown18);
		walk.string(asset.unknown20);
		walk.asset(ASSET_TYPE_FASTFILEMODULE, asset.fastFileModule);
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.scriptBundle);
		walk.string(asset.unknown38);
		walk.string(asset.unknown40);
		walk.string(asset.unknown48);
		walk.string(asset.unknown50);
		walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, asset.spawnSettings);
		if (const auto entries = walk.array(asset.unknown78, asset.numUnknown78, 7))
		{
			for (auto i = 0ull; i < asset.numUnknown78; i++)
			{
				walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, entries[i].settings);
			}
		}
		walk.array(asset.unknown88, asset.unknown88Size, 3);
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<game_type, GameType, ASSET_TYPE_GAMETYPE>;

	template <typename Walk>
	void game_type_table::walk(Walk walk, GameTypeTable& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_GAMETYPE, asset.gameTypes, asset.numGameTypes);
		walk.array(asset.unknown18, asset.numGameTypes, 3);
	}

	template class walked_asset<game_type_table, GameTypeTable, ASSET_TYPE_GAMETYPETABLE>;

	template <typename Walk>
	void sound_speaker_map::walk(Walk, SoundSpeakerMap&)
	{
	}

	template class walked_asset<sound_speaker_map, SoundSpeakerMap, ASSET_TYPE_SOUNDSPEAKERMAP>;

	template <typename Walk>
	void ai_shoot_styles_list::walk(Walk walk, AIShootStylesList& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_SCRIPT_BUNDLE, asset.styles, asset.numStyles);
	}

	template class walked_asset<ai_shoot_styles_list, AIShootStylesList, ASSET_TYPE_AISHOOTSTYLESLIST>;

	template <typename Walk>
	void operator_list::walk(Walk walk, OperatorList& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_OPERATOR, asset.operators, asset.numOperators);
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<operator_list, OperatorList, ASSET_TYPE_OPERATORLIST>;

	template <typename Walk>
	void conversation::walk(Walk walk, Conversation& asset)
	{
		if (const auto entries = walk.array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0u; i < asset.numEntries; i++)
			{
				if (entries[i].type == CONVERSATION_ENTRY_SOUND_EVENT)
				{
					walk.asset(ASSET_TYPE_SOUNDEVENT, entries[i].soundEvent);
				}
				walk.array(entries[i].unknown8, entries[i].numUnknown8, 1);
			}
		}
		walk.array(asset.unknown8, asset.numUnknown8, 3);
	}

	template class walked_asset<conversation, Conversation, ASSET_TYPE_CONVERSATION>;

	template <typename Walk>
	void dismemberment::walk(Walk walk, Dismemberment& asset)
	{
		if (const auto groups = walk.shared_array(asset.groups, asset.groupCount, 7))
		{
			for (auto i = 0u; i < asset.groupCount; i++)
			{
				if (const auto entries = walk.shared_array(groups[i].entries, groups[i].entryCount, 7))
				{
					for (auto j = 0u; j < groups[i].entryCount; j++)
					{
						walk.asset(ASSET_TYPE_VFX, entries[j].unknown28);
						walk.asset(ASSET_TYPE_VFX, entries[j].unknown30);
					}
				}
			}
		}

		walk.shared_array(asset.unknown10, asset.unknown10Count, 7);
	}

	template class walked_asset<dismemberment, Dismemberment, ASSET_TYPE_DISMEMBERMENT>;

	template <typename Walk>
	void custom_damage_pattern::walk(Walk walk, CustomDamagePattern& asset)
	{
		walk.shared_array(asset.entries, asset.entryCount, 3);
	}

	template class walked_asset<custom_damage_pattern, CustomDamagePattern, ASSET_TYPE_CUSTOMDAMAGEPATTERN>;

	template <typename Walk>
	void operator_skin::walk(Walk walk, OperatorSkin& asset)
	{
		walk_bundle_data(walk, asset.bundleData);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown78);
		walk.string(asset.unknown80);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown88);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown90);
		walk.asset(ASSET_TYPE_WEATHERLAYERMASK, asset.weatherLayerMask);
		walk.asset(ASSET_TYPE_VFX, asset.unknownA0);
		if (const auto dismemberments = walk.array(asset.dismemberments, asset.numDismemberments, 7))
		{
			for (auto i = 0u; i < asset.numDismemberments; i++)
			{
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, dismemberments[i].unknown0);
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, dismemberments[i].unknown8);
			}
		}
	}

	template class walked_asset<operator_skin, OperatorSkin, ASSET_TYPE_OPERATORSKIN>;

	template <typename Walk>
	void ai_obstacle::walk(Walk walk, AIObstacle& asset)
	{
		if (const auto data = walk.array(asset.data, 1, 7))
		{
			if (const auto shapes = walk.array(data->shapes, data->shapeCount, 7))
			{
				for (auto i = 0u; i < data->shapeCount; i++)
				{
					walk.shared_array(shapes[i].points, shapes[i].pointCount, 3);
				}
			}
		}
	}

	template class walked_asset<ai_obstacle, AIObstacle, ASSET_TYPE_AIOBSTACLE>;

	template <typename Walk>
	void char_coll_bounds::walk(Walk, CharCollBounds&)
	{
	}

	template class walked_asset<char_coll_bounds, CharCollBounds, ASSET_TYPE_CHARCOLLBOUNDS>;

	template <typename Walk>
	void pbg_post_fx_bundle_nvt::walk(Walk, PBGPostFxBundleNvt&)
	{
	}

	template class walked_asset<pbg_post_fx_bundle_nvt, PBGPostFxBundleNvt, ASSET_TYPE_PBGPOSTFXBUNDLENVT>;

	template <typename Walk>
	void weather_tile::walk(Walk walk, WeatherTile& asset)
	{
		walk_resident_load_def(walk, asset.loadDef);
		if (const auto images = walk.array(asset.data.images, asset.data.imageCount, 7))
		{
			for (auto i = 0u; i < asset.data.imageCount; i++)
			{
				walk.asset(ASSET_TYPE_IMAGE, images[i].unknown18);
				walk.asset(ASSET_TYPE_IMAGE, images[i].unknown20);
			}
		}
	}

	template class walked_asset<weather_tile, WeatherTile, ASSET_TYPE_WEATHERTILE>;

	template <typename Walk>
	void indoor_exclusion_tile::walk(Walk walk, IndoorExclusionTile& asset)
	{
		walk_data_blob(walk, asset.blob);
		walk_resident_load_def(walk, asset.loadDef);
		walk.array(asset.unknown98, asset.unknown98Count, 1);
	}

	template class walked_asset<indoor_exclusion_tile, IndoorExclusionTile, ASSET_TYPE_INDOOREXCLUSIONTILE>;

	template <typename Walk>
	void xanim_tree::walk(Walk walk, XAnimTree& asset)
	{
		walk.array(asset.unknown10, asset.unknown10Count * 2, 7);
		if (const auto entries = walk.array(asset.entries, asset.entryCount, 7))
		{
			for (auto i = 0u; i < asset.entryCount; i++)
			{
				walk.asset(ASSET_TYPE_XANIMTREE, entries[i].tree);
				walk.asset(ASSET_TYPE_XANIMPARTS, entries[i].anim);
				walk.asset(ASSET_TYPE_XANIMNODE, entries[i].node);
			}
		}
	}

	template class walked_asset<xanim_tree, XAnimTree, ASSET_TYPE_XANIMTREE>;

	template <typename Walk>
	void localize_asset_entry_dev::walk(Walk walk, LocalizeAssetEntryDev& asset)
	{
		walk.string(asset.value);
	}

	template class walked_asset<localize_asset_entry_dev, LocalizeAssetEntryDev, ASSET_TYPE_LOCALIZEASSETENTRYDEV>;

	template <typename Walk>
	void xanim_set_parameters::walk(Walk walk, XAnimSetParameters& asset)
	{
		walk.asset(ASSET_TYPE_HYPERPOSEASMASSET, asset.hyperPose);
		if (const auto entries = walk.array(asset.entries, asset.entryCount, 7))
		{
			for (auto i = 0u; i < asset.entryCount; i++)
			{
				walk.script_string(entries[i].name);
				walk.asset(ASSET_TYPE_HYPERPOSEASMASSET, entries[i].hyperPose);
			}
		}
	}

	template class walked_asset<xanim_set_parameters, XAnimSetParameters, ASSET_TYPE_XANIMSETPARAMETERS>;

	namespace
	{
		template <typename Walk>
		void walk_weapon_tunables_rumble(Walk& walk, WeaponTunablesRumble& rumble)
		{
			walk.script_string(rumble.unknown10);
			walk.script_string(rumble.unknown14);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, rumble.graph);
			walk.asset(ASSET_TYPE_CURVE, rumble.curve);
		}
	}

	template <typename Walk>
	void weapon_tunables::walk(Walk walk, WeaponTunables& asset)
	{
		if (const auto table = walk.array(asset.table, 1, 7))
		{
			walk.array(table->values, table->count, 3);
		}

		walk.array(asset.unknown2F68, asset.unknown2F68Count, 1);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2F58);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2F60);
		for (auto& set : asset.curveSets)
		{
			for (auto& curve : set.curves)
			{
				walk.asset(ASSET_TYPE_CURVE, curve);
			}
		}

		for (auto& pair : asset.valueSets)
		{
			for (auto& set : pair.sets)
			{
				walk.shared_array(set.unknown0, set.unknown0Count, 3);
				walk.shared_array(set.unknown8, set.unknown8Count, 3);
				walk.shared_array(set.unknown10, set.unknown8Count, 3);
			}
		}

		if (const auto rumbles = walk.shared_array(asset.classRumbles, 38, 7))
		{
			for (auto i = 0; i < 38; i++)
			{
				walk_weapon_tunables_rumble(walk, rumbles[i]);
			}
		}

		if (const auto rumbles = walk.shared_array(asset.rumbles, asset.rumbleCount, 7))
		{
			for (auto i = 0; i < asset.rumbleCount; i++)
			{
				if (const auto rumble = walk.shared_array(rumbles[i], 1, 7))
				{
					walk_weapon_tunables_rumble(walk, *rumble);
				}
			}
		}

		for (auto& row : asset.unknown1B98)
		{
			for (auto& entry : row)
			{
				walk.script_string(entry.unknown0);
			}
		}

		for (auto& curve : asset.unknown30E8.curves)
		{
			walk.asset(ASSET_TYPE_CURVE, curve);
		}

		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown31C8.unknown0);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown31C8.unknown8);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown31C8.unknown98);
		walk.asset(ASSET_TYPE_RUMBLE_GRAPH, asset.unknown31C8.unknownA0);
		for (auto& set : asset.unknown53C8.sets)
		{
			for (auto& curve : set.curves)
			{
				walk.asset(ASSET_TYPE_CURVE, curve);
			}
		}

		for (auto& curve : asset.unknown5530.curves)
		{
			walk.asset(ASSET_TYPE_CURVE, curve);
		}
	}

	template class walked_asset<weapon_tunables, WeaponTunables, ASSET_TYPE_WEAPONTUNABLES>;

	template <typename Walk>
	void reactive_audio_package::walk(Walk walk, ReactiveAudioPackage& asset)
	{
		for (auto& params : asset.unknown8)
		{
			walk.asset(ASSET_TYPE_REACTIVEAUDIOPARAMS, params);
		}
		for (auto& params : asset.unknown120)
		{
			walk.asset(ASSET_TYPE_REACTIVEAUDIOPARAMS, params);
		}
	}

	template class walked_asset<reactive_audio_package, ReactiveAudioPackage, ASSET_TYPE_REACTIVEAUDIOPACKAGE>;

	template <typename Walk>
	void ambient_sfx_package::walk(Walk, AmbientSfxPackage&)
	{
	}

	template class walked_asset<ambient_sfx_package, AmbientSfxPackage, ASSET_TYPE_AMBIENTSFXPACKAGE>;

	template <typename Walk>
	void object_store_project::walk(Walk walk, ObjectStoreProject& asset)
	{
		walk_shared_asset_array(walk, ASSET_TYPE_STORAGEFILE, asset.storageFiles, asset.numStorageFiles);
	}

	template class walked_asset<object_store_project, ObjectStoreProject, ASSET_TYPE_OBJECTSTOREPROJECT>;

	template <typename Walk>
	void object_store_game_mode::walk(Walk walk, ObjectStoreGameMode& asset)
	{
		if (const auto files = walk.shared_array(asset.files, 10, 7))
		{
			for (auto i = 0; i < 10; i++)
			{
				if (const auto file = walk.shared_array(files[i], 1, 7))
				{
					walk.asset(ASSET_TYPE_STORAGEFILE, file->storageFile);
				}
			}
		}
		if (const auto entries = walk.shared_array(asset.entries, asset.numEntries, 7))
		{
			for (auto i = 0u; i < asset.numEntries; i++)
			{
				if (const auto entry = walk.shared_array(entries[i], 1, 7))
				{
					walk.asset(ASSET_TYPE_STORAGEFILE, entry->storageFile);
				}
			}
		}
	}

	template class walked_asset<object_store_game_mode, ObjectStoreGameMode, ASSET_TYPE_OBJECTSTOREGAMEMODE>;

	template <typename Walk>
	void procedural_bone_lod_settings::walk(Walk, ProceduralBoneLodSettings&)
	{
	}

	template class walked_asset<procedural_bone_lod_settings, ProceduralBoneLodSettings, ASSET_TYPE_PROCEDURALBONELODSETTINGS>;

	template <typename Walk>
	void snd_master_preset::walk(Walk, SndMasterPreset&)
	{
	}

	template class walked_asset<snd_master_preset, SndMasterPreset, ASSET_TYPE_SNDMASTERPRESET>;

	template <typename Walk>
	void material_flipbook_params::walk(Walk walk, MaterialFlipbookParams& asset)
	{
		if (const auto curves = walk.shared_array(asset.curves, asset.curveCount, 7))
		{
			for (auto i = 0u; i < asset.curveCount; i++)
			{
				walk.array(curves[i].keys, curves[i].numKeys, 3);
			}
		}
	}

	template class walked_asset<material_flipbook_params, MaterialFlipbookParams, ASSET_TYPE_MATERIALFLIPBOOKPARAMS>;

	template <typename Walk>
	void material_uv_distortion_params::walk(Walk walk, MaterialUVDistortionParams& asset)
	{
		if (const auto curves = walk.shared_array(asset.curves, asset.curveCount, 7))
		{
			for (auto i = 0u; i < asset.curveCount; i++)
			{
				walk.array(curves[i].keys, curves[i].numKeys, 3);
			}
		}
	}

	template class walked_asset<material_uv_distortion_params, MaterialUVDistortionParams, ASSET_TYPE_MATERIALUVDISTORTIONPARAMS>;

	template <typename Walk>
	void reactive_vfx_package::walk(Walk walk, ReactiveVfxPackage& asset)
	{
		for (auto& vfx : asset.unknown10)
		{
			walk.asset(ASSET_TYPE_VFX, vfx);
		}
		for (auto& vfx : asset.unknown130)
		{
			walk.asset(ASSET_TYPE_VFX, vfx);
		}
		walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, asset.next);
	}

	template class walked_asset<reactive_vfx_package, ReactiveVfxPackage, ASSET_TYPE_REACTIVEVFXPACKAGE>;

	template <typename Walk>
	void attachment_blueprint::walk(Walk walk, AttachmentBlueprint& asset)
	{
		for (auto& model : asset.models)
		{
			walk.asset(ASSET_TYPE_XMODEL, model);
		}
		for (auto& image : asset.images)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}
		walk.asset(ASSET_TYPE_TRACER, asset.tracer);
		walk.asset(ASSET_TYPE_IMPACTFXTABLE, asset.impactFxTable);
		walk.asset(ASSET_TYPE_SFX_PACKAGE, asset.sfxPackage);
		walk.asset(ASSET_TYPE_SOUNDBANKPACKAGE, asset.soundBankPackage);
		for (auto& bank : asset.soundBankTransients)
		{
			walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, bank);
		}
		for (auto& model : asset.unknown98)
		{
			walk.asset(ASSET_TYPE_XMODEL, model);
		}
		walk.asset(ASSET_TYPE_WEAPONWEARABLE, asset.wearable);
		for (auto& reticle : asset.reticles)
		{
			walk.asset(ASSET_TYPE_RETICLE, reticle);
		}
		for (auto& laser : asset.lasers)
		{
			walk.asset(ASSET_TYPE_LASER, laser);
		}
		for (auto& bundle : asset.postFxBundles)
		{
			walk.asset(ASSET_TYPE_PBGPOSTFXBUNDLENVT, bundle);
		}
		for (auto& string : asset.unknown110)
		{
			walk.string(string);
		}
		walk.script_string(asset.unknown168);
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.scriptBundle);
		walk_bundle_data(walk, asset.data);
		walk.asset(ASSET_TYPE_WORLDMODELATTACHMENT, asset.worldModelAttachment);
		if (const auto toggles = walk.shared_array(asset.boneToggles, asset.boneToggleCount, 7))
		{
			for (auto i = 0u; i < asset.boneToggleCount; i++)
			{
				walk.asset(ASSET_TYPE_BONETOGGLEPARAMS, toggles[i].params);
			}
		}
	}

	template class walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>;

	template <typename Walk>
	void weapon_blueprint::walk(Walk walk, WeaponBlueprint& asset)
	{
		walk.asset(ASSET_TYPE_XMODEL, asset.model);
		for (auto& attachment : asset.attachments)
		{
			walk.asset(ASSET_TYPE_ATTACHMENT, attachment);
		}
		for (auto& blueprint : asset.attachmentBlueprints)
		{
			walk.asset(ASSET_TYPE_ATTACHMENTBLUEPRINT, blueprint);
		}
		for (auto& image : asset.images)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}
		walk.string(asset.unknown198);
		walk.string(asset.unknown190);
		walk.asset(ASSET_TYPE_CAMO, asset.camo);
		walk_bundle_data(walk, asset.data);
		if (const auto attachments = walk.array(asset.extraAttachments, asset.extraAttachmentCount, 7))
		{
			for (auto i = 0u; i < asset.extraAttachmentCount; i++)
			{
				walk.asset(ASSET_TYPE_ATTACHMENT, attachments[i]);
			}
		}
	}

	template class walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>;

	template <typename Walk>
	void reactive_operator::walk(Walk walk, ReactiveOperator& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_REACTIVEVFXPACKAGE, asset.unknown8, asset.numUnknown8);
		walk_asset_array(walk, ASSET_TYPE_REACTIVEVFXPACKAGE, asset.unknown10, asset.numUnknown10);
		walk_asset_array(walk, ASSET_TYPE_REACTIVEAUDIOPACKAGE, asset.unknown18, asset.numUnknown18);
		walk_asset_array(walk, ASSET_TYPE_REACTIVEAUDIOPACKAGE, asset.unknown20, asset.numUnknown20);
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.footstepVfx);
	}

	template class walked_asset<reactive_operator, ReactiveOperator, ASSET_TYPE_REACTIVEOPERATOR>;

	template <typename Walk>
	void player_spawn_settings::walk(Walk, PlayerSpawnSettings&)
	{
	}

	template class walked_asset<player_spawn_settings, PlayerSpawnSettings, ASSET_TYPE_PLAYERSPAWNSETTINGS>;

	template <typename Walk>
	void water_buoyancy::walk(Walk walk, WaterBuoyancy& asset)
	{
		if (const auto groups = walk.array(asset.groups, asset.numGroups, 7))
		{
			for (auto i = 0u; i < asset.numGroups; i++)
			{
				walk_water_buoyancy_entries(walk, groups[i].entries, groups[i].numEntries);
			}
		}
		walk_water_buoyancy_entries(walk, asset.unknown10, asset.numUnknown10);
		walk_water_buoyancy_entries(walk, asset.unknown18, asset.numUnknown18);
	}

	template class walked_asset<water_buoyancy, WaterBuoyancy, ASSET_TYPE_WATERBUOYANCY>;

	template <typename Walk>
	void generic_blueprint::walk(Walk walk, GenericBlueprint& asset)
	{
		walk.string(asset.unknown10);
		walk.asset(ASSET_TYPE_GENERICBLUEPRINT, asset.parent);
		if (const auto models = walk.shared_array(asset.models, asset.numModels, 7))
		{
			for (auto i = 0u; i < asset.numModels; i++)
			{
				walk.asset(ASSET_TYPE_XMODEL, models[i].model);
			}
		}
		if (const auto models = walk.shared_array(asset.compositeModels, asset.numCompositeModels, 7))
		{
			for (auto i = 0u; i < asset.numCompositeModels; i++)
			{
				walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, models[i].model);
			}
		}
		if (const auto vfx = walk.array(asset.vfx, asset.numVfx, 7))
		{
			for (auto i = 0u; i < asset.numVfx; i++)
			{
				walk.asset(ASSET_TYPE_VFX, vfx[i].vfx);
			}
		}
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<generic_blueprint, GenericBlueprint, ASSET_TYPE_GENERICBLUEPRINT>;

	template <typename Walk>
	void download_group_set::walk(Walk walk, DownloadGroupSet& asset)
	{
		walk.array(asset.unknown18, asset.unknown18Count, 7);
		walk.array(asset.unknown20, asset.unknown20Count, 7);
		walk.array(asset.unknown28, asset.unknown28Count, 7);
	}

	template class walked_asset<download_group_set, DownloadGroupSet, ASSET_TYPE_DOWNLOADGROUPSET>;

	template <typename Walk>
	void objective::walk(Walk walk, Objective& asset)
	{
		walk_bundle_data(walk, asset.data);
		for (auto& image : asset.images)
		{
			walk.asset(ASSET_TYPE_IMAGE, image);
		}

		walk.asset(ASSET_TYPE_CALLOUTMARKERPING, asset.calloutMarkerPing);
	}

	template class walked_asset<objective, Objective, ASSET_TYPE_OBJECTIVE>;

	template <typename Walk>
	void compass_data::walk(Walk walk, CompassData& asset)
	{
		walk_images(walk, asset.images8);
		walk.asset(ASSET_TYPE_IMAGE, asset.image180);
		walk.asset(ASSET_TYPE_IMAGE, asset.image198);
		walk.asset(ASSET_TYPE_IMAGE, asset.image1A0);
		walk_images(walk, asset.images1B0);
		walk_images(walk, asset.images1E0);
		walk_images(walk, asset.images1F8);
		walk_images(walk, asset.images210);
		walk_images(walk, asset.images2B0);
		walk_images(walk, asset.images2C8);
		walk_images(walk, asset.images2E0);
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<compass_data, CompassData, ASSET_TYPE_COMPASSDATA>;

	template <typename Walk>
	void physics_debug_data::walk(Walk walk, PhysicsDebugData& asset)
	{
		if (const auto values40 = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown38; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				walk.array(value40.unknown0, value40.unknown10, 3);
				walk.array(value40.unknown8, value40.unknown14, 1);
				walk.array(value40.unknown20, value40.unknown18, 3);
			}
		}
		if (const auto values50 = walk.array(asset.unknown50, asset.unknown48, 7))
		{
			for (auto i50 = 0u; i50 < asset.unknown48; i50++)
			{
				auto& value50 = asset.unknown50[i50];
				walk.array(value50.unknown0, value50.unknown10, 3);
				walk.array(value50.unknown8, value50.unknown14, 1);
				walk.array(value50.unknown20, value50.unknown18, 3);
			}
		}
		if (const auto values60 = walk.array(asset.unknown60, asset.unknown58, 7))
		{
			for (auto i60 = 0u; i60 < asset.unknown58; i60++)
			{
				auto& value60 = asset.unknown60[i60];
				walk.array(value60.unknown0, value60.unknown10, 3);
				walk.array(value60.unknown8, value60.unknown14, 1);
				walk.array(value60.unknown20, value60.unknown18, 3);
			}
		}
		if (const auto values70 = walk.array(asset.unknown70, asset.unknown68, 7))
		{
			for (auto i70 = 0u; i70 < asset.unknown68; i70++)
			{
				auto& value70 = asset.unknown70[i70];
				walk.array(value70.unknown0, value70.unknown10, 3);
				walk.array(value70.unknown8, value70.unknown14, 1);
				walk.array(value70.unknown20, value70.unknown18, 3);
			}
		}
		if (const auto values80 = walk.array(asset.unknown80, asset.unknown78, 7))
		{
			for (auto i80 = 0u; i80 < asset.unknown78; i80++)
			{
				auto& value80 = asset.unknown80[i80];
				walk.array(value80.unknown0, value80.unknown10, 3);
				walk.array(value80.unknown8, value80.unknown14, 1);
				walk.array(value80.unknown20, value80.unknown18, 3);
			}
		}
	}

	template class walked_asset<physics_debug_data, PhysicsDebugData, ASSET_TYPE_PHYSICS_DEBUG_DATA>;

	template <typename Walk>
	void pbgbloom::walk(Walk walk, Pbgbloom& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown8);
	}

	template class walked_asset<pbgbloom, Pbgbloom, ASSET_TYPE_PBGBLOOM>;

	template <typename Walk>
	void pbgcolor::walk(Walk, PBGColor&)
	{
	}

	template class walked_asset<pbgcolor, PBGColor, ASSET_TYPE_PBGCOLOR>;

	template <typename Walk>
	void pbgeffects::walk(Walk, PbgEffects&)
	{
	}

	template class walked_asset<pbgeffects, PbgEffects, ASSET_TYPE_PBGEFFECTS>;

	template <typename Walk>
	void atmosphericfog::walk(Walk, Atmosphericfog&)
	{
	}

	template class walked_asset<atmosphericfog, Atmosphericfog, ASSET_TYPE_ATMOSPHERICFOG>;

	template <typename Walk>
	void volumetricfog::walk(Walk, Volumetricfog&)
	{
	}

	template class walked_asset<volumetricfog, Volumetricfog, ASSET_TYPE_VOLUMETRICFOG>;

	template <typename Walk>
	void gscgdb::walk(Walk walk, Gscgdb& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
	}

	template class walked_asset<gscgdb, Gscgdb, ASSET_TYPE_GSCGDB>;

	template <typename Walk>
	void materialstandard::walk(Walk, MaterialStandard&)
	{
	}

	template class walked_asset<materialstandard, MaterialStandard, ASSET_TYPE_MATERIALSTANDARD>;

	template <typename Walk>
	void battlechattertree::walk(Walk walk, Battlechattertree& asset)
	{
		walk.array(asset.unknown10, asset.unknown20, 7);
		walk.array(asset.unknown18, asset.unknown2C, 7);
	}

	template class walked_asset<battlechattertree, Battlechattertree, ASSET_TYPE_BATTLECHATTERTREE>;

	template <typename Walk>
	void battlechatterevent::walk(Walk walk, Battlechatterevent& asset)
	{
		walk.script_strings(asset.unknown20, asset.unknown38);
		walk.array(asset.unknown28, asset.unknown38, 3);
		walk.array(asset.unknown30, asset.unknown38, 0);
		walk.array(asset.unknown8, asset.unknown64, 7);
		walk.array(asset.unknown10, asset.unknown68, 7);
		walk.script_strings(asset.unknown18, asset.unknown6C);
	}

	template class walked_asset<battlechatterevent, Battlechatterevent, ASSET_TYPE_BATTLECHATTEREVENT>;

	template <typename Walk>
	void xboneset::walk(Walk walk, XBoneSet& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
		walk.array(asset.unknown18, asset.unknown8, 3);
	}

	template class walked_asset<xboneset, XBoneSet, ASSET_TYPE_XBONESET>;

	template <typename Walk>
	void radianttelemetry::walk(Walk walk, RadiantTelemetry& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 3);
		walk.array(asset.unknown20, asset.unknown18, 3);
		walk.array(asset.unknown28, asset.unknown18, 3);
		walk.array(asset.unknown38, asset.unknown30, 3);
		walk.array(asset.unknown48, asset.unknown40, 3);
		walk.array(asset.unknown58, asset.unknown50, 3);
		walk.array(asset.unknown68, asset.unknown60, 3);
		walk.array(asset.unknown78, asset.unknown70, 0);
		walk.array(asset.unknown80, asset.unknown90, 63);
		walk.array(asset.unknown88, asset.unknown94, 3);
		walk.array(asset.unknown98, asset.unknownA8, 63);
		walk.array(asset.unknownA0, asset.unknownAC, 3);
	}

	template class walked_asset<radianttelemetry, RadiantTelemetry, ASSET_TYPE_RADIANTTELEMETRY>;

	template <typename Walk>
	void timelapsesky::walk(Walk walk, Timelapsesky& asset)
	{
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown8, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown8; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.asset(ASSET_TYPE_IMAGE, value18.unknown0);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown8, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown8; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.asset(ASSET_TYPE_IMAGE, value20.unknown0);
			}
		}
		walk.array(asset.unknown28, asset.unknown8, 3);
	}

	template class walked_asset<timelapsesky, Timelapsesky, ASSET_TYPE_TIMELAPSESKY>;

	template <typename Walk>
	void materialdebugdata::walk(Walk walk, Materialdebugdata& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
	}

	template class walked_asset<materialdebugdata, Materialdebugdata, ASSET_TYPE_MATERIALDEBUGDATA>;

	template <typename Walk>
	void reactivestageset::walk(Walk, ReactiveStageSet&)
	{
	}

	template class walked_asset<reactivestageset, ReactiveStageSet, ASSET_TYPE_REACTIVESTAGESET>;

	template <typename Walk>
	void operator_asset::walk(Walk walk, Operator& asset)
	{
		if (const auto values40 = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown38; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				walk.asset(ASSET_TYPE_OPERATORSKIN, value40.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown48);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown50);
		walk.string(asset.unknown58);
		walk.string(asset.unknown60);
		walk.string(asset.unknown78);
		if (const auto values30 = walk.array(asset.unknown30, asset.unknown2C, 7))
		{
			for (auto i30 = 0u; i30 < asset.unknown2C; i30++)
			{
				auto& value30 = asset.unknown30[i30];
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, value30.unknown0);
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, value30.unknown8);
			}
		}
		walk.array(asset.unknown90, asset.unknownA8, 7);
		walk.array(asset.unknown98, asset.unknownA8, 7);
		if (const auto valuesA0 = walk.array(asset.unknownA0, asset.unknownA8, 7))
		{
			for (auto iA0 = 0u; iA0 < asset.unknownA8; iA0++)
			{
				auto& valueA0 = asset.unknownA0[iA0];
				walk_bundle_value(walk, valueA0.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_XBONESET, asset.unknown18);
		if (const auto valuesD0 = walk.array(asset.unknownD0, asset.unknownC8, 7))
		{
			for (auto iD0 = 0u; iD0 < asset.unknownC8; iD0++)
			{
				auto& valueD0 = asset.unknownD0[iD0];
				walk.asset(ASSET_TYPE_OPERATORVOICEPACKAGE, valueD0.unknown0);
			}
		}
	}

	template class walked_asset<operator_asset, Operator, ASSET_TYPE_OPERATOR>;

	template <typename Walk>
	void socialplayerprofile::walk(Walk walk, Socialplayerprofile& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value10.unknown0);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown18, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown18; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value20.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown30);
	}

	template class walked_asset<socialplayerprofile, Socialplayerprofile, ASSET_TYPE_SOCIALPLAYERPROFILE>;

	template <typename Walk>
	void xanimparammodifier::walk(Walk walk, Xanimparammodifier& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.array(value10.unknown0, value10.unknown8, 3);
				walk.array(value10.unknown10, value10.unknownC, 0);
			}
		}
	}

	template class walked_asset<xanimparammodifier, Xanimparammodifier, ASSET_TYPE_XANIMPARAMMODIFIER>;

	template <typename Walk>
	void emote::walk(Walk walk, Emote& asset)
	{
		walk.asset(ASSET_TYPE_GESTURE, asset.unknown18);
		walk.asset(ASSET_TYPE_GESTURE, asset.unknown20);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown68);
	}

	template class walked_asset<emote, Emote, ASSET_TYPE_EMOTE>;

	template <typename Walk>
	void emotetransient::walk(Walk walk, Emotetransient& asset)
	{
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown8);
	}

	template class walked_asset<emotetransient, Emotetransient, ASSET_TYPE_EMOTETRANSIENT>;

	template <typename Walk>
	void worldmodelattachment::walk(Walk walk, WorldModelAttachment& asset)
	{
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown8);
	}

	template class walked_asset<worldmodelattachment, WorldModelAttachment, ASSET_TYPE_WORLDMODELATTACHMENT>;

	template <typename Walk>
	void sndweaponreflectiondeltatweaks::walk(Walk, SndWeaponReflectionDeltaTweaks&)
	{
	}

	template class walked_asset<sndweaponreflectiondeltatweaks, SndWeaponReflectionDeltaTweaks, ASSET_TYPE_SNDWEAPONREFLECTIONDELTATWEAKS>;

	template <typename Walk>
	void spray::walk(Walk walk, Spray& asset)
	{
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown8);
		walk.array(asset.unknown10, asset.unknown28, 7);
		walk.array(asset.unknown18, asset.unknown28, 7);
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown28, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown28; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk_bundle_value(walk, value20.unknown0);
			}
		}
	}

	template class walked_asset<spray, Spray, ASSET_TYPE_SPRAY>;

	template <typename Walk>
	void aibcsoundaliastable::walk(Walk walk, Aibcsoundaliastable& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values0_1 = walk.array(value8.unknown0, value8.unknown10, 7))
				{
					for (auto i0_1 = 0u; i0_1 < value8.unknown10; i0_1++)
					{
						auto& value0_1 = value8.unknown0[i0_1];
						walk.script_strings(value0_1.unknown0, value0_1.unknown8);
					}
				}
			}
		}
		walk.script_strings(asset.unknown18, asset.unknown20);
	}

	template class walked_asset<aibcsoundaliastable, Aibcsoundaliastable, ASSET_TYPE_AIBCSOUNDALIASTABLE>;

	template <typename Walk>
	void airoutine::walk(Walk walk, Airoutine& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values8_1 = walk.array(value8.unknown8, value8.unknown10, 7))
				{
					for (auto i8_1 = 0u; i8_1 < value8.unknown10; i8_1++)
					{
						auto& value8_1 = value8.unknown8[i8_1];
						walk.asset(ASSET_TYPE_AIACTIONSETTINGS, value8_1.unknown20);
					}
				}
			}
		}
	}

	template class walked_asset<airoutine, Airoutine, ASSET_TYPE_AIROUTINE>;

	template <typename Walk>
	void shockwave::walk(Walk walk, Shockwave& asset)
	{
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown28, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown28; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.asset(ASSET_TYPE_VFX, value18.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_VFX, asset.unknown20);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknown8);
		walk.asset(ASSET_TYPE_IMPULSEMOTION, asset.unknown70);
		walk.asset(ASSET_TYPE_CURVE, asset.unknownD0);
		if (const auto values10 = walk.array(asset.unknown10, asset.unknownEC, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknownEC; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_SHOCK, value10.unknown8);
				walk.asset(ASSET_TYPE_RUMBLE, value10.unknown10);
				walk.asset(ASSET_TYPE_IMPULSEMOTION, value10.unknown30);
			}
		}
	}

	template class walked_asset<shockwave, Shockwave, ASSET_TYPE_SHOCKWAVE>;

	template <typename Walk>
	void playerlookatprofile::walk(Walk, Playerlookatprofile&)
	{
	}

	template class walked_asset<playerlookatprofile, Playerlookatprofile, ASSET_TYPE_PLAYERLOOKATPROFILE>;

	template <typename Walk>
	void ai_token_collections::walk(Walk walk, AiTokenCollections& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values10_1 = walk.array(value8.unknown10, value8.unknown18, 7))
				{
					for (auto i10_1 = 0u; i10_1 < value8.unknown18; i10_1++)
					{
						auto& value10_1 = value8.unknown10[i10_1];
						walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value10_1.unknown0);
						walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value10_1.unknown8);
					}
				}
			}
		}
	}

	template class walked_asset<ai_token_collections, AiTokenCollections, ASSET_TYPE_AI_TOKEN_COLLECTIONS>;

	template <typename Walk>
	void ai_token_definitions::walk(Walk walk, AiTokenDefinitions& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value8.unknown0);
			}
		}
	}

	template class walked_asset<ai_token_definitions, AiTokenDefinitions, ASSET_TYPE_AI_TOKEN_DEFINITIONS>;

	template <typename Walk>
	void ai_token_stealing_definitions::walk(Walk walk, AiTokenStealingDefinitions& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value8.unknown0);
			}
		}
	}

	template class walked_asset<ai_token_stealing_definitions, AiTokenStealingDefinitions, ASSET_TYPE_AI_TOKEN_STEALING_DEFINITIONS>;

	template <typename Walk>
	void ai_token_types::walk(Walk walk, AiTokenTypes& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value8.unknown0);
			}
		}
	}

	template class walked_asset<ai_token_types, AiTokenTypes, ASSET_TYPE_AI_TOKEN_TYPES>;

	template <typename Walk>
	void posematchingasmconfig::walk(Walk walk, PoseMatchingAsmConfig& asset)
	{
		walk.script_strings(asset.unknown8, asset.unknown18);
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_POSEMATCHINGTRANSITIONSET, value10.unknown0);
			}
		}
	}

	template class walked_asset<posematchingasmconfig, PoseMatchingAsmConfig, ASSET_TYPE_POSEMATCHINGASMCONFIG>;

	template <typename Walk>
	void deployableweaponconfig::walk(Walk walk, DeployableWeaponConfig& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown40);
	}

	template class walked_asset<deployableweaponconfig, DeployableWeaponConfig, ASSET_TYPE_DEPLOYABLEWEAPONCONFIG>;

	template <typename Walk>
	void parachutedata::walk(Walk walk, Parachutedata& asset)
	{
		walk.asset(ASSET_TYPE_CAMO, asset.unknown8);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown10);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown18);
		walk.array(asset.unknown20, asset.unknown38, 7);
		walk.array(asset.unknown28, asset.unknown38, 7);
		if (const auto values30 = walk.array(asset.unknown30, asset.unknown38, 7))
		{
			for (auto i30 = 0u; i30 < asset.unknown38; i30++)
			{
				auto& value30 = asset.unknown30[i30];
				walk_bundle_value(walk, value30.unknown0);
			}
		}
	}

	template class walked_asset<parachutedata, Parachutedata, ASSET_TYPE_PARACHUTEDATA>;

	template <typename Walk>
	void weatherimpactsfxtable::walk(Walk walk, WeatherImpactSfxTable& asset)
	{
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown8);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown10);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown18);
	}

	template class walked_asset<weatherimpactsfxtable, WeatherImpactSfxTable, ASSET_TYPE_WEATHERIMPACTSFXTABLE>;

	template <typename Walk>
	void indexedlisttype::walk(Walk walk, Indexedlisttype& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		walk.script_strings(asset.unknown18, asset.unknown20);
	}

	template class walked_asset<indexedlisttype, Indexedlisttype, ASSET_TYPE_INDEXEDLISTTYPE>;

	template <typename Walk>
	void volumetricsmokesettings::walk(Walk walk, VolumetricSmokeSettings& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown10);
		walk.asset(ASSET_TYPE_VFX, asset.unknown18);
		walk.asset(ASSET_TYPE_VFX, asset.unknown28);
		walk.asset(ASSET_TYPE_VFX, asset.unknown30);
		walk.asset(ASSET_TYPE_VFX, asset.unknown40);
		walk.asset(ASSET_TYPE_VFX, asset.unknown48);
		walk.asset(ASSET_TYPE_VFX, asset.unknown58);
		walk.asset(ASSET_TYPE_VFX, asset.unknown60);
		walk.array(asset.unknown70, asset.unknown68, 3);
		if (const auto values78 = walk.array(asset.unknown78, asset.unknown68, 7))
		{
			for (auto i78 = 0u; i78 < asset.unknown68; i78++)
			{
				auto& value78 = asset.unknown78[i78];
				walk.asset(ASSET_TYPE_VFX, value78.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_VFX, asset.unknown108);
		walk.asset(ASSET_TYPE_VFX, asset.unknown110);
		walk.asset(ASSET_TYPE_VFX, asset.unknown138);
		walk.asset(ASSET_TYPE_VFX, asset.unknown140);
		walk.asset(ASSET_TYPE_VFX, asset.unknown168);
		walk.asset(ASSET_TYPE_VFX, asset.unknown170);
		walk.asset(ASSET_TYPE_VFX, asset.unknown198);
		walk.asset(ASSET_TYPE_VFX, asset.unknown1A0);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown1C8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown200);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown210);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown220);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown228);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown268);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown288);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2A8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2C0);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2E8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown380);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown3B0);
	}

	template class walked_asset<volumetricsmokesettings, VolumetricSmokeSettings, ASSET_TYPE_VOLUMETRICSMOKESETTINGS>;

	template <typename Walk>
	void timeline::walk(Walk walk, Timeline& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown10);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown18);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown20);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.string(asset.unknown60);
		walk.string(asset.unknown68);
		walk.string(asset.unknown70);
		walk.string(asset.unknown78);
		walk.string(asset.unknown80);
		walk.array(asset.unknownD8, asset.unknownF0, 7);
		walk.array(asset.unknownE0, asset.unknownF0, 7);
		if (const auto valuesE8 = walk.array(asset.unknownE8, asset.unknownF0, 7))
		{
			for (auto iE8 = 0u; iE8 < asset.unknownF0; iE8++)
			{
				auto& valueE8 = asset.unknownE8[iE8];
				walk_bundle_value(walk, valueE8.unknown0);
			}
		}
	}

	template class walked_asset<timeline, Timeline, ASSET_TYPE_TIMELINE>;

	template <typename Walk>
	void radar::walk(Walk walk, Radar& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown20);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
	}

	template class walked_asset<radar, Radar, ASSET_TYPE_RADAR>;

	template <typename Walk>
	void contraildata::walk(Walk walk, Contraildata& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown8);
		walk.asset(ASSET_TYPE_VFX, asset.unknown10);
		walk.array(asset.unknown18, asset.unknown30, 7);
		walk.array(asset.unknown20, asset.unknown30, 7);
		if (const auto values28 = walk.array(asset.unknown28, asset.unknown30, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknown30; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				walk_bundle_value(walk, value28.unknown0);
			}
		}
	}

	template class walked_asset<contraildata, Contraildata, ASSET_TYPE_CONTRAILDATA>;

	template <typename Walk>
	void vehleanoutanimcurveset::walk(Walk walk, VehLeanOutAnimCurveSet& asset)
	{
		walk.asset(ASSET_TYPE_CURVE, asset.unknown8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown10);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown18);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown20);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown28);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown30);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown38);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown40);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown48);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown50);
	}

	template class walked_asset<vehleanoutanimcurveset, VehLeanOutAnimCurveSet, ASSET_TYPE_VEHLEANOUTANIMCURVESET>;

	template <typename Walk>
	void objectstoretitleidgroup::walk(Walk, Objectstoretitleidgroup&)
	{
	}

	template class walked_asset<objectstoretitleidgroup, Objectstoretitleidgroup, ASSET_TYPE_OBJECTSTORETITLEIDGROUP>;

	template <typename Walk>
	void sndzoneweather::walk(Walk walk, SndZoneWeather& asset)
	{
		walk.asset(ASSET_TYPE_SNDZONEWEATHER, asset.unknown8);
		walk.asset(ASSET_TYPE_SNDFILTER, asset.unknown60);
		walk.asset(ASSET_TYPE_SNDFILTER, asset.unknownB8);
		walk.asset(ASSET_TYPE_SNDFILTER, asset.unknown110);
		walk.asset(ASSET_TYPE_SNDFILTER, asset.unknown168);
	}

	template class walked_asset<sndzoneweather, SndZoneWeather, ASSET_TYPE_SNDZONEWEATHER>;

	template <typename Walk>
	void weatherprecipitationsfxpackage::walk(Walk, WeatherPrecipitationSfxPackage&)
	{
	}

	template class walked_asset<weatherprecipitationsfxpackage, WeatherPrecipitationSfxPackage, ASSET_TYPE_WEATHERPRECIPITATIONSFXPACKAGE>;

	template <typename Walk>
	void footstepsurfacetable::walk(Walk, FootstepSurfaceTable&)
	{
	}

	template class walked_asset<footstepsurfacetable, FootstepSurfaceTable, ASSET_TYPE_FOOTSTEPSURFACETABLE>;

	template <typename Walk>
	void weatherdistantsfxpackage::walk(Walk, WeatherDistantSfxPackage&)
	{
	}

	template class walked_asset<weatherdistantsfxpackage, WeatherDistantSfxPackage, ASSET_TYPE_WEATHERDISTANTSFXPACKAGE>;

	template <typename Walk>
	void hyperpose::walk(Walk walk, Hyperpose& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown18, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown18; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.array(value8.unknown0, value8.unknown2C, 1);
				walk.array(value8.unknown8, value8.unknown2E, 1);
				walk.array(value8.unknown10, value8.unknown30, 1);
				walk.array(value8.unknown18, value8.unknown30, 1);
				walk.array(value8.unknown20, value8.unknown32, 1);
			}
		}
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown1A, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown1A; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_XANIMPARTS, value10.unknown0);
			}
		}
	}

	template class walked_asset<hyperpose, Hyperpose, ASSET_TYPE_HYPERPOSE>;

	template <typename Walk>
	void iktarget::walk(Walk, Iktarget&)
	{
	}

	template class walked_asset<iktarget, Iktarget, ASSET_TYPE_IKTARGET>;

	template <typename Walk>
	void physicsbodyqualitylibrary::walk(Walk walk, Physicsbodyqualitylibrary& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 15);
	}

	template class walked_asset<physicsbodyqualitylibrary, Physicsbodyqualitylibrary, ASSET_TYPE_PHYSICSBODYQUALITYLIBRARY>;

	template <typename Walk>
	void physicsmotionpropertieslibrary::walk(Walk walk, Physicsmotionpropertieslibrary& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 15);
	}

	template class walked_asset<physicsmotionpropertieslibrary, Physicsmotionpropertieslibrary, ASSET_TYPE_PHYSICSMOTIONPROPERTIESLIBRARY>;

	template <typename Walk>
	void impulsemotion::walk(Walk walk, ImpulseMotion& asset)
	{
		walk.asset(ASSET_TYPE_CURVE, asset.unknown88);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown90);
		walk.asset(ASSET_TYPE_CURVE, asset.unknownB0);
		walk.asset(ASSET_TYPE_PERLINNOISE, asset.unknownB8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown1A8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown1B0);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown1C0);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown1C8);
		walk.asset(ASSET_TYPE_PERLINNOISE, asset.unknown1D0);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2C0);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2C8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2D8);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown2E0);
		walk.asset(ASSET_TYPE_PERLINNOISE, asset.unknown2E8);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknown2F8);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown300);
	}

	template class walked_asset<impulsemotion, ImpulseMotion, ASSET_TYPE_IMPULSEMOTION>;

	template <typename Walk>
	void bestplaycam::walk(Walk, Bestplaycam&)
	{
	}

	template class walked_asset<bestplaycam, Bestplaycam, ASSET_TYPE_BESTPLAYCAM>;

	template <typename Walk>
	void aidebugdata::walk(Walk walk, Aidebugdata& asset)
	{
		walk.array(asset.unknown8, asset.unknown10, 3);
		walk.array(asset.unknown18, asset.unknown20, 3);
		walk.array(asset.unknown28, asset.unknown30, 3);
		walk.array(asset.unknown38, asset.unknown40, 3);
	}

	template class walked_asset<aidebugdata, Aidebugdata, ASSET_TYPE_AIDEBUGDATA>;

	template <typename Walk>
	void soundbankpackage::walk(Walk walk, SoundBankPackage& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, value8.unknown0);
			}
		}
	}

	template class walked_asset<soundbankpackage, SoundBankPackage, ASSET_TYPE_SOUNDBANKPACKAGE>;

	template <typename Walk>
	void perlinnoise::walk(Walk, Perlinnoise&)
	{
	}

	template class walked_asset<perlinnoise, Perlinnoise, ASSET_TYPE_PERLINNOISE>;

	template <typename Walk>
	void dismembermenttype::walk(Walk walk, DismembermentType& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_VFX, value10.unknown28);
				walk.asset(ASSET_TYPE_VFX, value10.unknown30);
				walk.asset(ASSET_TYPE_VFX, value10.unknown38);
				walk.asset(ASSET_TYPE_VFX, value10.unknown40);
			}
		}
	}

	template class walked_asset<dismembermenttype, DismembermentType, ASSET_TYPE_DISMEMBERMENTTYPE>;

	template <typename Walk>
	void deatheffect::walk(Walk walk, DeathEffect& asset)
	{
		if (const auto values40 = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown38; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, value40.unknown8);
			}
		}
	}

	template class walked_asset<deatheffect, DeathEffect, ASSET_TYPE_DEATHEFFECT>;

	template <typename Walk>
	void weaponsndreflectionzone::walk(Walk walk, WeaponSndReflectionZone& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown18, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown18; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_WEAPONSNDREFLECTIONS, value8.unknown0);
				walk.asset(ASSET_TYPE_WEAPONSNDREFLECTIONS, value8.unknown8);
			}
		}
		walk.array(asset.unknown10, asset.unknown18, 7);
	}

	template class walked_asset<weaponsndreflectionzone, WeaponSndReflectionZone, ASSET_TYPE_WEAPONSNDREFLECTIONZONE>;

	template <typename Walk>
	void weaponsndreflections::walk(Walk walk, Weaponsndreflections& asset)
	{
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown8);
		if (const auto values88 = walk.array(asset.unknown88, asset.unknown11F, 7))
		{
			for (auto i88 = 0u; i88 < asset.unknown11F; i88++)
			{
				auto& value88 = asset.unknown88[i88];
				walk.asset(ASSET_TYPE_SNDADSR, value88.unknown10);
			}
		}
		if (const auto values90 = walk.array(asset.unknown90, asset.unknown120, 7))
		{
			for (auto i90 = 0u; i90 < asset.unknown120; i90++)
			{
				auto& value90 = asset.unknown90[i90];
				walk.asset(ASSET_TYPE_SNDADSR, value90.unknown10);
			}
		}
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownA0);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownA8);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownB0);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownB8);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownC0);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownC8);
		walk.asset(ASSET_TYPE_SNDADSR, asset.unknownD0);
	}

	template class walked_asset<weaponsndreflections, Weaponsndreflections, ASSET_TYPE_WEAPONSNDREFLECTIONS>;

	template <typename Walk>
	void objectstoreddlconfig::walk(Walk walk, ObjectStoreDDLConfig& asset)
	{
		if (const auto entries = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i = 0u; i < asset.unknown8; i++)
			{
				if (const auto entry = walk.array(entries[i], 1, 7))
				{
					walk.string(entry->unknown8);
					walk.string(entry->unknown10);
				}
			}
		}
	}

	template class walked_asset<objectstoreddlconfig, ObjectStoreDDLConfig, ASSET_TYPE_OBJECTSTOREDDLCONFIG>;

	template <typename Walk>
	void objectstoreddlconfiggroup::walk(Walk, Objectstoreddlconfiggroup&)
	{
	}

	template class walked_asset<objectstoreddlconfiggroup, Objectstoreddlconfiggroup, ASSET_TYPE_OBJECTSTOREDDLCONFIGGROUP>;

	template <typename Walk>
	void grappleweapontunables::walk(Walk, GrappleWeaponTunables&)
	{
	}

	template class walked_asset<grappleweapontunables, GrappleWeaponTunables, ASSET_TYPE_GRAPPLEWEAPONTUNABLES>;

	template <typename Walk>
	void codcasterteamcustomization::walk(Walk walk, CodcasterTeamCustomization& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown10);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown18);
	}

	template class walked_asset<codcasterteamcustomization, CodcasterTeamCustomization, ASSET_TYPE_CODCASTERTEAMCUSTOMIZATION>;

	template <typename Walk>
	void hyperposeasmasset::walk(Walk walk, HyperPoseAsmAsset& asset)
	{
		walk.asset(ASSET_TYPE_HYPERPOSE, asset.unknown8);
		walk.asset(ASSET_TYPE_HYPERPOSEGAMEFEATURES, asset.unknown10);
	}

	template class walked_asset<hyperposeasmasset, HyperPoseAsmAsset, ASSET_TYPE_HYPERPOSEASMASSET>;

	template <typename Walk>
	void bulletpenetrationset::walk(Walk, BulletPenetrationSet&)
	{
	}

	template class walked_asset<bulletpenetrationset, BulletPenetrationSet, ASSET_TYPE_BULLETPENETRATIONSET>;

	template <typename Walk>
	void lensflare::walk(Walk walk, LensFlare& asset)
	{
		walk.array(asset.unknown18, asset.unknown10, 3);
		walk.array(asset.unknown28, asset.unknown20, 3);
	}

	template class walked_asset<lensflare, LensFlare, ASSET_TYPE_LENSFLARE>;

	template <typename Walk>
	void assetstreamcollection::walk(Walk walk, Assetstreamcollection& asset)
	{
		walk.array(asset.unknown8, asset.unknown18, 7);
		walk.array(asset.unknown10, asset.unknown1C, 7);
	}

	template class walked_asset<assetstreamcollection, Assetstreamcollection, ASSET_TYPE_ASSETSTREAMCOLLECTION>;

	template <typename Walk>
	void sndvolmod::walk(Walk, Sndvolmod&)
	{
	}

	template class walked_asset<sndvolmod, Sndvolmod, ASSET_TYPE_SNDVOLMOD>;

	template <typename Walk>
	void omnvar::walk(Walk, Omnvar&)
	{
	}

	template class walked_asset<omnvar, Omnvar, ASSET_TYPE_OMNVAR>;

	template <typename Walk>
	void bulletcracksfx::walk(Walk, BulletCrackSfx&)
	{
	}

	template class walked_asset<bulletcracksfx, BulletCrackSfx, ASSET_TYPE_BULLETCRACKSFX>;

	template <typename Walk>
	void heatmapradar::walk(Walk walk, Heatmapradar& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_IMAGE, value10.unknown18);
			}
		}
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.array(asset.unknown40, asset.unknown58, 7);
		walk.array(asset.unknown48, asset.unknown58, 7);
		if (const auto values50 = walk.array(asset.unknown50, asset.unknown58, 7))
		{
			for (auto i50 = 0u; i50 < asset.unknown58; i50++)
			{
				auto& value50 = asset.unknown50[i50];
				walk_bundle_value(walk, value50.unknown0);
			}
		}
	}

	template class walked_asset<heatmapradar, Heatmapradar, ASSET_TYPE_HEATMAPRADAR>;

	template <typename Walk>
	void unlockfeeditem::walk(Walk walk, Unlockfeeditem& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
		walk.array(asset.unknown38, asset.unknown30, 3);
	}

	template class walked_asset<unlockfeeditem, Unlockfeeditem, ASSET_TYPE_UNLOCKFEEDITEM>;

	template <typename Walk>
	void codcastergameplaystat::walk(Walk walk, Codcastergameplaystat& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
	}

	template class walked_asset<codcastergameplaystat, Codcastergameplaystat, ASSET_TYPE_CODCASTERGAMEPLAYSTAT>;

	template <typename Walk>
	void sndchannels::walk(Walk walk, Sndchannels& asset)
	{
		walk.array(asset.unknown8, asset.unknown10, 7);
	}

	template class walked_asset<sndchannels, Sndchannels, ASSET_TYPE_SNDCHANNELS>;

	template <typename Walk>
	void omnvarlist::walk(Walk, Omnvarlist&)
	{
	}

	template class walked_asset<omnvarlist, Omnvarlist, ASSET_TYPE_OMNVARLIST>;

	template <typename Walk>
	void materialfloattable::walk(Walk, MaterialFloatTable&)
	{
	}

	template class walked_asset<materialfloattable, MaterialFloatTable, ASSET_TYPE_MATERIALFLOATTABLE>;

	template <typename Walk>
	void hyperposegamefeatures::walk(Walk walk, Hyperposegamefeatures& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown20, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown20; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.array(value8.unknown0, value8.unknownA, 3);
			}
		}
		walk.array(asset.unknown10, asset.unknown21, 0);
		walk.array(asset.unknown18, asset.unknown22, 7);
	}

	template class walked_asset<hyperposegamefeatures, Hyperposegamefeatures, ASSET_TYPE_HYPERPOSEGAMEFEATURES>;

	template <typename Walk>
	void grenadeutilityspec::walk(Walk walk, Grenadeutilityspec& asset)
	{
		walk.array(asset.unknown10, asset.unknown20, 7);
		walk.array(asset.unknown30, asset.unknown40, 7);
		walk.array(asset.unknown48, asset.unknown5C, 3);
		walk.array(asset.unknown50, asset.unknown60, 3);
		walk.array(asset.unknown68, asset.unknown78, 7);
		walk.array(asset.unknown88, asset.unknown98, 7);
		walk.array(asset.unknownA0, asset.unknownB4, 3);
		walk.array(asset.unknownA8, asset.unknownB8, 3);
	}

	template class walked_asset<grenadeutilityspec, Grenadeutilityspec, ASSET_TYPE_GRENADEUTILITYSPEC>;

	template <typename Walk>
	void footstepdecaldescription::walk(Walk walk, FootstepDecalDescription& asset)
	{
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown18);
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown20);
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown28);
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown30);
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown38);
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown40);
	}

	template class walked_asset<footstepdecaldescription, FootstepDecalDescription, ASSET_TYPE_FOOTSTEPDECALDESCRIPTION>;

	template <typename Walk>
	void vehiclerevsfx::walk(Walk walk, Vehiclerevsfx& asset)
	{
		walk.array(asset.unknown48, asset.unknown5C, 3);
	}

	template class walked_asset<vehiclerevsfx, Vehiclerevsfx, ASSET_TYPE_VEHICLEREVSFX>;

	template <typename Walk>
	void foliagevfxtable::walk(Walk walk, Foliagevfxtable& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown8);
	}

	template class walked_asset<foliagevfxtable, Foliagevfxtable, ASSET_TYPE_FOLIAGEVFXTABLE>;

	template <typename Walk>
	void turretshootstyle::walk(Walk walk, TurretShootStyle& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 3);
	}

	template class walked_asset<turretshootstyle, TurretShootStyle, ASSET_TYPE_TURRETSHOOTSTYLE>;

	template <typename Walk>
	void foliageimpactfxtable::walk(Walk walk, FoliageImpactFxTable& asset)
	{
		walk.asset(ASSET_TYPE_FOLIAGESFXTABLE, asset.unknown8);
		walk.asset(ASSET_TYPE_FOLIAGESFXTABLE, asset.unknown10);
		walk.asset(ASSET_TYPE_FOLIAGESFXTABLE, asset.unknown18);
		walk.asset(ASSET_TYPE_FOLIAGEVFXTABLE, asset.unknown20);
		walk.asset(ASSET_TYPE_FOLIAGEVFXTABLE, asset.unknown28);
		walk.asset(ASSET_TYPE_FOLIAGEVFXTABLE, asset.unknown30);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown38);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown40);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknown48);
	}

	template class walked_asset<foliageimpactfxtable, FoliageImpactFxTable, ASSET_TYPE_FOLIAGEIMPACTFXTABLE>;

	template <typename Walk>
	void builddigest::walk(Walk walk, Builddigest& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.string(value10.unknown0);
				walk.string(value10.unknown18);
				walk.string(value10.unknown20);
				walk.string(value10.unknown28);
				walk.string(value10.unknown30);
			}
		}
	}

	template class walked_asset<builddigest, Builddigest, ASSET_TYPE_BUILDDIGEST>;

	template <typename Walk>
	void perk::walk(Walk walk, Perk& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_IMPULSEMOTION, asset.unknown40);
	}

	template class walked_asset<perk, Perk, ASSET_TYPE_PERK>;

	template <typename Walk>
	void gunnyarchetype::walk(Walk walk, Gunnyarchetype& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
		if (const auto values48 = walk.array(asset.unknown48, asset.unknown44, 7))
		{
			for (auto i48 = 0u; i48 < asset.unknown44; i48++)
			{
				auto& value48 = asset.unknown48[i48];
				walk.array(value48.unknown18, value48.unknown14, 7);
				walk.array(value48.unknown28, value48.unknown20, 7);
			}
		}
		walk.array(asset.unknown58, asset.unknown50, 7);
		if (const auto values68 = walk.array(asset.unknown68, asset.unknown60, 7))
		{
			for (auto i68 = 0u; i68 < asset.unknown60; i68++)
			{
				auto& value68 = asset.unknown68[i68];
				if (const auto values10_1 = walk.array(value68.unknown10, value68.unknownC, 7))
				{
					for (auto i10_1 = 0u; i10_1 < value68.unknownC; i10_1++)
					{
						auto& value10_1 = value68.unknown10[i10_1];
						walk.array(value10_1.unknown18, value10_1.unknown14, 7);
						walk.array(value10_1.unknown28, value10_1.unknown20, 7);
					}
				}
			}
		}
	}

	template class walked_asset<gunnyarchetype, Gunnyarchetype, ASSET_TYPE_GUNNYARCHETYPE>;

	template <typename Walk>
	void weatherlayer::walk(Walk walk, WeatherLayer& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown10);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown18);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown20);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown48);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown50);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown58);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown60);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownA8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownB0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownB8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownC0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown108);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown110);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown118);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown120);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown168);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown170);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown178);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown180);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1C8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1D0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1D8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1E0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown228);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown230);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown238);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown240);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown288);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown290);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown298);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2A0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2E8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2F0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2F8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown300);
	}

	template class walked_asset<weatherlayer, WeatherLayer, ASSET_TYPE_WEATHERLAYER>;

	template <typename Walk>
	void bloodtraildecaldescription::walk(Walk walk, BloodTrailDecalDescription& asset)
	{
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown40);
		walk.asset(ASSET_TYPE_VFX, asset.unknown48);
	}

	template class walked_asset<bloodtraildecaldescription, BloodTrailDecalDescription, ASSET_TYPE_BLOODTRAILDECALDESCRIPTION>;

	template <typename Walk>
	void pathdatatools::walk(Walk, Pathdatatools&)
	{
	}

	template class walked_asset<pathdatatools, Pathdatatools, ASSET_TYPE_PATHDATATOOLS>;

	template <typename Walk>
	void weatherlayermask::walk(Walk, WeatherLayerMask&)
	{
	}

	template class walked_asset<weatherlayermask, WeatherLayerMask, ASSET_TYPE_WEATHERLAYERMASK>;

	template <typename Walk>
	void gamemodeinit::walk(Walk walk, Gamemodeinit& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_FASTFILEMODULE, value10.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_GAMEMODEFEATUREFLAGS, asset.unknown18);
		walk.asset(ASSET_TYPE_FASTFILEMODULE, asset.unknown20);
		for (auto& string : asset.unknown28)
		{
			walk.string(string);
		}
		walk.string(asset.unknown70);
	}

	template class walked_asset<gamemodeinit, Gamemodeinit, ASSET_TYPE_GAMEMODEINIT>;

	template <typename Walk>
	void projectinit::walk(Walk walk, Projectinit& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
		for (auto& string : asset.unknown18)
		{
			walk.string(string);
		}
		walk.string(asset.unknownE8);
		walk.string(asset.unknownF0);
		walk.string(asset.unknownF8);
		walk.string(asset.unknown100);
		walk.string(asset.unknown110);
	}

	template class walked_asset<projectinit, Projectinit, ASSET_TYPE_PROJECTINIT>;

	template <typename Walk>
	void fastfilemodule::walk(Walk walk, FastFileModule& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknownC, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknownC; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.string(value10.unknown0);
			}
		}
	}

	template class walked_asset<fastfilemodule, FastFileModule, ASSET_TYPE_FASTFILEMODULE>;

	template <typename Walk>
	void glassmaterialsettings::walk(Walk, Glassmaterialsettings&)
	{
	}

	template class walked_asset<glassmaterialsettings, Glassmaterialsettings, ASSET_TYPE_GLASSMATERIALSETTINGS>;

	template <typename Walk>
	void visualscript::walk(Walk walk, Visualscript& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.array(value8.unknown28, value8.unknown38, 7);
				walk.array(value8.unknown30, value8.unknown3C, 7);
			}
		}
		walk.array(asset.unknown18, asset.unknown20, 3);
	}

	template class walked_asset<visualscript, Visualscript, ASSET_TYPE_VISUALSCRIPT>;

	template <typename Walk>
	void gamemodefeatureflags::walk(Walk, Gamemodefeatureflags&)
	{
	}

	template class walked_asset<gamemodefeatureflags, Gamemodefeatureflags, ASSET_TYPE_GAMEMODEFEATUREFLAGS>;

	template <typename Walk>
	void gamemodescenario::walk(Walk, Gamemodescenario&)
	{
	}

	template class walked_asset<gamemodescenario, Gamemodescenario, ASSET_TYPE_GAMEMODESCENARIO>;

	template <typename Walk>
	void weaponarchetype::walk(Walk walk, Weaponarchetype& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
	}

	template class walked_asset<weaponarchetype, Weaponarchetype, ASSET_TYPE_WEAPONARCHETYPE>;

	template <typename Walk>
	void notifgroup::walk(Walk, Notifgroup&)
	{
	}

	template class walked_asset<notifgroup, Notifgroup, ASSET_TYPE_NOTIFGROUP>;

	template <typename Walk>
	void operatorvoicepackage::walk(Walk walk, Operatorvoicepackage& asset)
	{
		walk.array(asset.unknown0, asset.unknown18, 7);
		walk.array(asset.unknown8, asset.unknown18, 7);
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk_bundle_value(walk, value10.unknown0);
			}
		}
		walk.string(asset.unknown30);
	}

	template class walked_global_asset<operatorvoicepackage, Operatorvoicepackage, ASSET_TYPE_OPERATORVOICEPACKAGE>;

	template <typename Walk>
	void rgblogitechprofile::walk(Walk walk, Rgblogitechprofile& asset)
	{
		walk.string(asset.unknown8);
	}

	template class walked_asset<rgblogitechprofile, Rgblogitechprofile, ASSET_TYPE_RGBLOGITECHPROFILE>;

	template <typename Walk>
	void indexedlisttypedev::walk(Walk walk, Indexedlisttypedev& asset)
	{
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.string(value10.unknown0);
			}
		}
	}

	template class walked_asset<indexedlisttypedev, Indexedlisttypedev, ASSET_TYPE_INDEXEDLISTTYPEDEV>;

	template <typename Walk>
	void sndbreathsettings::walk(Walk walk, Sndbreathsettings& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values8_1 = walk.array(value8.unknown8, value8.unknown10, 7))
				{
					for (auto i8_1 = 0u; i8_1 < value8.unknown10; i8_1++)
					{
						auto& value8_1 = value8.unknown8[i8_1];
						walk.array(value8_1.unknown0, value8_1.unknown8, 3);
						walk.array(value8_1.unknown10, value8_1.unknownC, 0);
					}
				}
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown28, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown28; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.array(value20.unknown0, value20.unknown8, 3);
				walk.array(value20.unknown10, value20.unknownC, 0);
			}
		}
	}

	template class walked_asset<sndbreathsettings, Sndbreathsettings, ASSET_TYPE_SNDBREATHSETTINGS>;

	template <typename Walk>
	void xlens::walk(Walk, Xlens&)
	{
	}

	template class walked_asset<xlens, Xlens, ASSET_TYPE_XLENS>;

	template <typename Walk>
	void sndhdrsettings::walk(Walk, Sndhdrsettings&)
	{
	}

	template class walked_asset<sndhdrsettings, Sndhdrsettings, ASSET_TYPE_SNDHDRSETTINGS>;

	template <typename Walk>
	void sndhdrloudness::walk(Walk, Sndhdrloudness&)
	{
	}

	template class walked_asset<sndhdrloudness, Sndhdrloudness, ASSET_TYPE_SNDHDRLOUDNESS>;

	template <typename Walk>
	void weaponwearable::walk(Walk walk, WeaponWearable& asset)
	{
		walk.array(asset.unknown8, asset.unknown20, 7);
		walk.array(asset.unknown10, asset.unknown20, 7);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown20, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown20; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk_bundle_value(walk, value18.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown28);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown30);
		walk.asset(ASSET_TYPE_XANIMPARTS, asset.unknown38);
		walk.asset(ASSET_TYPE_XANIMPARTS, asset.unknown40);
		walk.asset(ASSET_TYPE_XANIMPARTS, asset.unknownD8);
	}

	template class walked_asset<weaponwearable, WeaponWearable, ASSET_TYPE_WEAPONWEARABLE>;

	template <typename Walk>
	void operatorbonesync::walk(Walk walk, Operatorbonesync& asset)
	{
		walk.asset(ASSET_TYPE_XBONESET, asset.unknown8);
	}

	template class walked_asset<operatorbonesync, Operatorbonesync, ASSET_TYPE_OPERATORBONESYNC>;

	template <typename Walk>
	void metabonelist::walk(Walk, Metabonelist&)
	{
	}

	template class walked_asset<metabonelist, Metabonelist, ASSET_TYPE_METABONELIST>;

	template <typename Walk>
	void sndtagmanager::walk(Walk, Sndtagmanager&)
	{
	}

	template class walked_asset<sndtagmanager, Sndtagmanager, ASSET_TYPE_SNDTAGMANAGER>;

	template <typename Walk>
	void spikeprofilerconfig::walk(Walk, Spikeprofilerconfig&)
	{
	}

	template class walked_asset<spikeprofilerconfig, Spikeprofilerconfig, ASSET_TYPE_SPIKEPROFILERCONFIG>;

	template <typename Walk>
	void spikeprofilersettings::walk(Walk walk, Spikeprofilersettings& asset)
	{
		walk.asset(ASSET_TYPE_SPIKEPROFILERCONFIG, asset.unknown8);
	}

	template class walked_asset<spikeprofilersettings, Spikeprofilersettings, ASSET_TYPE_SPIKEPROFILERSETTINGS>;

	namespace
	{
		template <typename Walk>
		void walk_pose_transition(Walk& walk, PoseMatchingTransition& transition, const std::size_t count)
		{
			walk.array(transition.unknown0, count, 3);
			walk.array(transition.unknown10, transition.unknown8, 0);
		}

		template <typename Walk>
		void walk_ecs_component(Walk& walk, EcsComponent& component)
		{
			switch (component.type) // sub_3848720
			{
			case 0x63C129D9:
				walk_bytes(walk, component.data, 0x18, 7);
				break;
			case 0x46F69C73:
				walk_bytes(walk, component.data, 0x10, 3);
				break;
			case 0x52C74885:
				walk_bytes(walk, component.data, 0x30, 3);
				break;
			case 0xA2918703:
				walk_bytes(walk, component.data, 0x20, 3);
				break;
			}
		}

		template <typename Walk>
		void walk_ecs_entities(Walk& walk, EcsEntity*& field, const std::size_t count)
		{
			const auto entities = walk.array(field, count, 7);
			if (!entities)
			{
				return;
			}

			for (std::size_t i = 0; i < count; i++)
			{
				if (const auto components = walk.array(entities[i].unknown10, entities[i].unknown8, 7))
				{
					for (std::size_t j = 0; j < entities[i].unknown8; j++)
					{
						walk_ecs_component(walk, components[j]);
					}
				}

				walk_ecs_entities(walk, entities[i].unknown20, entities[i].unknown18);
			}
		}

		template <typename Walk>
		void walk_cinematic_values(Walk& walk, CinematicSceneValues& values)
		{
			walk.array(values.unknown0, values.unknown8, 7);
		}

		template <typename Walk>
		void walk_cinematic_node(Walk& walk, CinematicSceneNode& node)
		{
			if (const auto entries = walk.array(node.unknown0, node.unknown8, 7))
			{
				for (auto i = 0; i < node.unknown8; i++)
				{
					walk.string(entries[i].unknown8);
					walk_cinematic_values(walk, entries[i].unknown18);
				}
			}
		}

		template <typename Walk>
		void walk_cinematic_nodes(Walk& walk, CinematicSceneNode**& field, const std::size_t count)
		{
			if (const auto nodes = walk.array(field, count, 7))
			{
				for (std::size_t i = 0; i < count; i++)
				{
					if (const auto node = walk.array(nodes[i], 1, 7))
					{
						walk_cinematic_node(walk, *node);
					}
				}
			}
		}
	}

	template <typename Walk>
	void posematchingtransitionset::walk(Walk walk, PoseMatchingTransitionSet& asset)
	{
		walk.array(asset.unknown8, asset.unknown28, 7);
		walk.array(asset.unknown10, asset.unknown28, 1);

		if (const auto groups = walk.array(asset.unknown18, asset.unknown2A, 7))
		{
			for (auto i = 0; i < asset.unknown2A; i++)
			{
				walk.array(groups[i].unknown8, groups[i].unknown28, 7);
				walk_pose_transition(walk, groups[i].unknown10, asset.unknown28);
			}
		}

		if (const auto entries = walk.array(asset.unknown20, asset.unknown2C, 7))
		{
			for (auto i = 0; i < asset.unknown2C; i++)
			{
				walk_pose_transition(walk, entries[i].unknown8, asset.unknown28);
			}
		}
	}

	template class walked_asset<posematchingtransitionset, PoseMatchingTransitionSet, ASSET_TYPE_POSEMATCHINGTRANSITIONSET>;

	template <typename Walk>
	void mlmodel::walk(Walk walk, MLModel& asset)
	{
		if (asset.unknown8 == 0)
		{
			walk.array(asset.unknown18, asset.unknown10, 0);
		}
		else if (asset.unknown8 == 1)
		{
			if (const auto parts = walk.array(asset.unknown18Parts, asset.unknown10, 7))
			{
				for (std::size_t i = 0; i < asset.unknown10; i++)
				{
					walk.array(parts[i].unknown20, parts[i].unknown18, 0);
				}
			}
		}
	}

	template class walked_asset<mlmodel, MLModel, ASSET_TYPE_MLMODEL>;

	template <typename Walk>
	void unlockfeedconfig::walk(Walk walk, UnlockFeedConfig& asset)
	{
		walk.array(asset.unknown8.unknown0, asset.unknown8.unknown18, 7);
		walk.array(asset.unknown8.unknown8, asset.unknown8.unknown18, 7);
		if (const auto values = walk.array(asset.unknown8.unknown10, asset.unknown8.unknown18, 7))
		{
			for (auto i = 0u; i < asset.unknown8.unknown18; i++)
			{
				walk_bundle_value(walk, values[i].unknown0);
			}
		}

		walk.array(asset.unknown30, asset.unknown28, 7);
		if (const auto strings = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (std::size_t i = 0; i < asset.unknown38; i++)
			{
				walk.string(strings[i]);
			}
		}

		walk.array(asset.unknown50, asset.unknown48, 3);
		walk.array(asset.unknown60, asset.unknown58, 7);
		walk.array(asset.unknown70, asset.unknown68, 3);
		walk.array(asset.unknown80, asset.unknown78, 7);
		walk.array(asset.unknown90, asset.unknown88, 7);
		walk.array(asset.unknownA0, asset.unknown98, 7);
	}

	template class walked_asset<unlockfeedconfig, UnlockFeedConfig, ASSET_TYPE_UNLOCKFEEDCONFIG>;

	template <typename Walk>
	void sndcontext::walk(Walk walk, SndContextAsset& asset)
	{
		if (const auto entries = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i = 0u; i < asset.unknown10; i++)
			{
				walk.array(entries[i].unknown8, entries[i].unknown10, 7);
			}
		}
	}

	template class walked_asset<sndcontext, SndContextAsset, ASSET_TYPE_SNDCONTEXT>;

	template <typename Walk>
	void ecsasset::walk(Walk walk, EcsAsset& asset)
	{
		walk_ecs_entities(walk, asset.unknown10, asset.unknown8);
	}

	template class walked_asset<ecsasset, EcsAsset, ASSET_TYPE_ECSASSET>;

	template <typename Walk>
	void cinematicscene::walk(Walk walk, CinematicScene& asset)
	{
		walk_cinematic_values(walk, asset.unknown8);

		if (const auto tracks = walk.array(asset.unknown18, asset.unknown38, 7))
		{
			for (auto i = 0u; i < asset.unknown38; i++)
			{
				walk_cinematic_values(walk, tracks[i].unknown10);
				walk_cinematic_nodes(walk, tracks[i].unknown20, tracks[i].unknown28);
			}
		}

		if (const auto events = walk.array(asset.unknown20, asset.unknown3C, 7))
		{
			for (auto i = 0u; i < asset.unknown3C; i++)
			{
				walk_cinematic_values(walk, events[i].unknown8);
				walk_cinematic_nodes(walk, events[i].unknown18, events[i].unknown20);
			}
		}

		walk.array(asset.unknown28, asset.unknown3C + 1, 3);

		if (const auto nodes = walk.array(asset.unknown30, asset.unknown40, 7))
		{
			for (auto i = 0u; i < asset.unknown40; i++)
			{
				walk_cinematic_node(walk, nodes[i]);
			}
		}
	}

	template class walked_asset<cinematicscene, CinematicScene, ASSET_TYPE_CINEMATICSCENE>;
}
