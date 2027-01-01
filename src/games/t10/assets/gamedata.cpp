#include <std_include.hpp>
#include "gamedata.hpp"
#include "rawfile.hpp"

namespace zonetool::t10
{
	namespace
	{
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
			walk.array(group.unknown18, group.numUnknown18, 7);
		}

		template <typename Walk>
		void walk_objective_entry(Walk& walk, ObjectiveDataEntry& entry)
		{
			walk.string(entry.unknown0);
			if (const auto groups = walk.array(entry.groups, entry.numGroups, 7))
			{
				for (auto i = 0u; i < entry.numGroups; i++)
				{
					walk_objective_group(walk, groups[i]);
				}
			}
			walk_objective_group(walk, entry.group);
		}

		template <typename Walk>
		void walk_equipment_sfx_lists(Walk& walk, EquipmentSfxList* lists, const unsigned int count)
		{
			for (auto i = 0u; i < count; i++)
			{
				walk.array(lists[i].records, lists[i].numRecords, 7);
			}
		}

		template <typename Walk>
		void walk_equipment_sfx_group(Walk& walk, EquipmentSfxGroup& group, const unsigned int num_records) // sub_286D6E0
		{
			if (const auto sounds = walk.array(group.sounds, group.numSounds, 7))
			{
				for (auto i = 0u; i < group.numSounds; i++)
				{
					walk.string(sounds[i].name);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, sounds[i].unknown8);
					walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, sounds[i].unknown10);
				}
			}

			if (const auto pairs = walk.array(group.pairs, group.numSounds, 7))
			{
				for (auto i = 0u; i < group.numSounds; i++)
				{
					walk.array(pairs[i].unknown0, num_records, 7);
					walk.array(pairs[i].unknown8, num_records, 7);
				}
			}

			walk.array(group.unknown8, group.numSounds, 7);
			walk.array(group.unknown10, group.numSounds, 7);
			walk.array(group.unknown18, group.numSounds, 7);
			walk.array(group.unknown20, group.numSounds, 7);
			walk.array(group.unknown28, group.numSounds, 7);
			walk.array(group.unknown30, group.numSounds, 7);
			walk.array(group.unknown38, group.numSounds, 7);
			walk.array(group.unknown40, group.numSounds, 7);
			walk.array(group.unknown48, group.numSounds, 7);
			if (const auto lists = walk.array(group.lists, group.numLists, 7))
			{
				walk_equipment_sfx_lists(walk, lists, group.numLists);
			}
		}

		template <typename Walk, typename T>
		void walk_storage_file_entries(Walk& walk, T**& field, const std::size_t count)
		{
			const auto entries = walk.keyed(field, count, 7);
			if (!entries)
			{
				return;
			}

			for (std::size_t i = 0; i < count; i++)
			{
				if (const auto entry = walk.keyed(entries[i], 1, 7))
				{
					walk.asset(ASSET_TYPE_STORAGEFILE, entry->file);
				}
			}
		}

		std::pair<std::size_t, std::uint32_t> ecs_data_layout(const unsigned int type)
		{
			switch (type)
			{
			case 0xC6718B87:
				return {0x2B0, 7};
			case 0x63C129D9:
				return {0x18, 7};
			case 0x46F69C73:
				return {0x10, 3};
			case 0x52C74885:
				return {0x30, 3};
			case 0xA2918703:
				return {0x20, 3};
			default:
				return {0, 0};
			}
		}

		std::pair<std::size_t, std::uint32_t> tracker_footstep_data_layout(const unsigned int kind)
		{
			switch (kind)
			{
			case 0xC6718B87:
				return {0x298, 7};
			case 0x63C129D9:
				return {0x18, 7};
			case 0x46F69C73:
				return {0x10, 3};
			case 0x52C74885:
				return {0x30, 3};
			case 0xA2918703:
				return {0x20, 3};
			default:
				return {0, 0};
			}
		}

		template <typename Walk>
		void walk_tracker_footstep_nodes(Walk& walk, TrackerFootstepFxNode*& field, const std::uint64_t count)
		{
			const auto nodes = walk.array(field, count, 7);
			if (!nodes)
			{
				return;
			}

			for (auto i = 0ull; i < count; i++)
			{
				if (const auto elements = walk.array(nodes[i].elements, nodes[i].numElements, 7))
				{
					for (auto j = 0ull; j < nodes[i].numElements; j++)
					{
						const auto [size, alignment] = tracker_footstep_data_layout(elements[j].kind);
						if (size)
						{
							walk.array(elements[j].data, size, alignment);
						}
					}
				}
				walk_tracker_footstep_nodes(walk, nodes[i].children, nodes[i].numChildren);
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
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.keyed_string(value10.unknown0);
				walk.keyed_string(value10.unknown8);
			}
		}
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown38);
	}

	template class walked_asset<codcaster_data, CodcasterData, ASSET_TYPE_CODCASTERDATA>;

	template <typename Walk>
	void light_state::walk(Walk walk, LightState& asset) // sub_2880970
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.image); // sub_28C1450
		walk.asset(ASSET_TYPE_VFX, asset.vfx);
		walk.asset(ASSET_TYPE_MATERIAL, asset.material0);
		walk.asset(ASSET_TYPE_MATERIAL, asset.material1);
		walk.asset(ASSET_TYPE_IMAGE, asset.image0);
		walk.asset(ASSET_TYPE_IMAGE, asset.image1);
		walk.keyed_string(asset.unknownD0);
		walk.keyed_string(asset.unknownD8);
	}

	template class walked_asset<light_state, LightState, ASSET_TYPE_LIGHTSTATE>;

	template <typename Walk>
	void ai_interaction::walk(Walk walk, AIInteraction& asset)
	{
		walk.script_string(asset.unknown10);
		walk.script_strings(asset.unknown30, asset.unknown28);
		walk.script_strings(asset.unknown40, asset.unknown38);
		walk.script_strings(asset.unknown50, asset.unknown48);
		walk.script_strings(asset.unknown60, asset.unknown58);
		walk.script_strings(asset.unknown70, asset.unknown68);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown88, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown88; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.script_string(value18.unknown0);
				walk.script_string(value18.unknown4);
				walk.script_string(value18.unknown8);
				walk.asset(ASSET_TYPE_AI_ASM, value18.unknown10);
				if (const auto values18_1 = walk.array(value18.unknown18, value18.unknown20, 7))
				{
					for (auto i18_1 = 0u; i18_1 < value18.unknown20; i18_1++)
					{
						auto& value18_1 = value18.unknown18[i18_1];
						walk.asset(ASSET_TYPE_AI_ANIM_SET, value18_1.unknown0);
					}
				}
				walk.script_string(value18.unknown24);
				walk.script_string(value18.unknown28);
				walk.script_string(value18.unknown2C);
				walk.script_string(value18.unknown30);
				walk.script_string(value18.unknown34);
				walk.script_string(value18.unknown38);
				walk.script_string(value18.unknown3C);
				walk.script_string(value18.unknown40);
				walk.script_string(value18.unknown44);
			}
		}
		if (const auto values80 = walk.array(asset.unknown80, asset.unknown78, 7))
		{
			for (auto i80 = 0u; i80 < asset.unknown78; i80++)
			{
				auto& value80 = asset.unknown80[i80];
				walk.script_string(value80.unknown0);
				walk.script_string(value80.unknown4);
				walk.script_string(value80.unknown8);
				walk.script_string(value80.unknownC);
				if (const auto values18_1 = walk.array(value80.unknown18, value80.unknown10, 3))
				{
					for (auto i18_1 = 0u; i18_1 < value80.unknown10; i18_1++)
					{
						auto& value18_1 = value80.unknown18[i18_1];
						walk.script_string(value18_1.unknown0);
						walk.script_string(value18_1.unknown4);
					}
				}
			}
		}
		walk.asset(ASSET_TYPE_BEHAVIORSEQUENCER, asset.unknown20);
		walk_bundle_data(walk, asset.unknown98);
	}

	template class walked_asset<ai_interaction, AIInteraction, ASSET_TYPE_AI_INTERACTION>;

	template <typename Walk>
	void objective_data::walk(Walk walk, ObjectiveData& asset)
	{
		walk.keyed_string(asset.unknown8);
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown10, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown10; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				if (const auto values0_1 = walk.array(value18.unknown0, value18.unknown10, 7))
				{
					for (auto i0_1 = 0u; i0_1 < value18.unknown10; i0_1++)
					{
						auto& value0_1 = value18.unknown0[i0_1];
						walk.keyed_string(value0_1.unknown0);
						walk.asset(ASSET_TYPE_IMAGE, value0_1.unknown8);
					}
				}
				walk.array(value18.unknown8, value18.unknown14, 7);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown30, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown30; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.keyed_string(value20.unknown0);
				walk.asset(ASSET_TYPE_IMAGE, value20.unknown8);
			}
		}
		walk.array(asset.unknown28, asset.unknown34, 7);
	}

	template class walked_asset<objective_data, ObjectiveData, ASSET_TYPE_OBJECTIVEDATA>;

	template <typename Walk>
	void font::walk(Walk walk, Font& asset)
	{
		walk.array(asset.unknown28, asset.unknown30, 1);
		walk.keyed(asset.unknown48, asset.unknown58 + 1, 0);
		walk.keyed(asset.unknown40, asset.unknown64 + 1, 0);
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
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.keyed_string(value10.unknown10);
				walk.keyed_string(value10.unknown18);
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
		walk.array(asset.unknown8, asset.unknown30, 31);
		walk.array(asset.unknown10, asset.unknown34, 3);
		walk.array(asset.unknown18, asset.unknown38, 3);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown20);
	}

	template class walked_asset<ziv_art, ZivArt, ASSET_TYPE_ZIVART>;

	template <typename Walk>
	void achievement::walk(Walk walk, Achievement& asset)
	{
		walk.keyed_string(asset.unknown18);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown20);
	}

	template class walked_asset<achievement, Achievement, ASSET_TYPE_ACHIEVEMENT>;

	template <typename Walk>
	void achievement_list::walk(Walk walk, AchievementList& asset)
	{
		walk.string(asset.unknown8);
		walk_asset_array(walk, ASSET_TYPE_ACHIEVEMENT, asset.achievements, asset.numAchievements);
	}

	template class walked_asset<achievement_list, AchievementList, ASSET_TYPE_ACHIEVEMENTLIST>;

	template <typename Walk>
	void league_play_seasons::walk(Walk walk, LeaguePlaySeasons& asset)
	{
		if (const auto values8 = walk.keyed(asset.unknown8, asset.unknown18, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown18; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.keyed(value8.unknown8, value8.unknown2C, 7);
				walk.keyed(value8.unknown10, value8.unknown30, 7);
			}
		}
		walk.keyed(asset.unknown10, asset.unknown1C, 3);
		walk.keyed(asset.unknown28, asset.unknown20, 7); // sub_287FE40
	}

	template class walked_asset<league_play_seasons, LeaguePlaySeasons, ASSET_TYPE_LEAGUEPLAYSEASONS>;

	template <typename Walk>
	void callout_marker_ping_metadata::walk(Walk walk, CalloutMarkerPingMetadata& asset)
	{
		walk_asset_array(walk, ASSET_TYPE_CALLOUTMARKERPING, asset.pings, asset.numPings);
	}

	template class walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>;

	template <typename Walk>
	void game_mode_def::walk(Walk walk, GameMode& asset)
	{
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown8);
		walk.asset(ASSET_TYPE_GAMETYPETABLE, asset.unknown10);
		walk.asset(ASSET_TYPE_MAPTABLE, asset.unknown18);
		walk.asset(ASSET_TYPE_BULLET_PENETRATION, asset.unknown20);
		walk.keyed_string(asset.unknown28);
		walk.keyed_string(asset.unknown30);
		walk.keyed_string(asset.unknown38);
		walk.keyed_string(asset.unknown40);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown60);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown68);
		walk.asset(ASSET_TYPE_CODCASTERTEAMCUSTOMIZATION, asset.unknownA0);
	}

	template class walked_asset<game_mode_def, GameMode, ASSET_TYPE_GAMEMODE>;

	template <typename Walk>
	void project::walk(Walk walk, Project& asset)
	{
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown10, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown10; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.asset(ASSET_TYPE_GAMEMODE, value18.unknown0);
			}
		}
		walk.string(asset.unknown20);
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
		walk.keyed_string(asset.unknown1C0);
		walk_bundle_data(walk, asset.unknown1C8);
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
			}
		}
	}

	template class walked_asset<snd_table, SndTable, ASSET_TYPE_SNDTABLE>;

	template <typename Walk>
	void equipment_sfx::walk(Walk walk, EquipmentSfx& asset)
	{
		const auto groups = walk.array(asset.groups, 5, 7);
		if (groups)
		{
			for (auto i = 0; i < 5; i++)
			{
				walk_equipment_sfx_group(walk, groups[i], asset.numRecords);
			}
		}

		if (const auto names = walk.array(asset.names, asset.numNames, 7))
		{
			for (auto i = 0u; i < asset.numNames; i++)
			{
				walk.string(names[i].name);
			}
		}

		const auto num_indexed = groups ? groups[0].numSounds : 0;
		for (auto& indexed : asset.unknown1D0)
		{
			if (const auto entries = walk.array(indexed, num_indexed, 7))
			{
				for (auto i = 0u; i < num_indexed; i++)
				{
					walk.array(entries[i].unknown0, asset.numNames, 3);
				}
			}
		}

		if (const auto records = walk.array(asset.unknown1C8, asset.numNames, 7))
		{
			for (auto i = 0u; i < asset.numNames; i++)
			{
				walk.array(records[i], asset.numRecords, 7);
			}
		}

		walk.array(asset.unknown1E8, asset.numRecords, 7);
		walk_equipment_sfx_lists(walk, asset.lists, 7);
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
		walk.keyed_string(asset.unknown8);
		walk.keyed_string(asset.unknown10);
		walk.keyed_string(asset.unknown18);
		walk.keyed_string(asset.unknown20);
		walk.keyed_string(asset.unknown28);
		if (const auto values38 = walk.keyed(asset.unknown38, asset.unknown34, 7))
		{
			for (auto i38 = 0u; i38 < asset.unknown34; i38++)
			{
				auto& value38 = asset.unknown38[i38];
				walk.asset(ASSET_TYPE_OBJECTSTOREDDLCONFIG, value38.unknown0);
			}
		}
		if (const auto values48 = walk.keyed(asset.unknown48, asset.unknown40, 7))
		{
			for (auto i48 = 0u; i48 < asset.unknown40; i48++)
			{
				auto& value48 = asset.unknown48[i48];
				walk.keyed_string(value48.unknown0);
			}
		}
		if (const auto values58 = walk.keyed(asset.unknown58, asset.unknown50, 7))
		{
			for (auto i58 = 0u; i58 < asset.unknown50; i58++)
			{
				auto& value58 = asset.unknown58[i58];
				walk.keyed_string(value58.unknown0);
			}
		}
		walk.keyed(asset.unknown68, asset.unknown60, 7);
		walk.keyed_string(asset.unknown90);
	}

	template class walked_asset<storage_file, StorageFile, ASSET_TYPE_STORAGEFILE>;

	template <typename Walk>
	void tracker_footstep_fx::walk(Walk walk, TrackerFootstepFx& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown8);
		walk.asset(ASSET_TYPE_VFX, asset.unknown10);
		walk.asset(ASSET_TYPE_VFX, asset.unknown18);
		walk.asset(ASSET_TYPE_VFX, asset.unknown20);
		walk.asset(ASSET_TYPE_VFX, asset.unknown28);
		walk.asset(ASSET_TYPE_VFX, asset.unknown30);
		walk.asset(ASSET_TYPE_VFX, asset.unknown38);
		walk.asset(ASSET_TYPE_VFX, asset.unknown40);
		walk.asset(ASSET_TYPE_VFX, asset.unknown48);
		walk.asset(ASSET_TYPE_VFX, asset.unknown50);
		walk.asset(ASSET_TYPE_VFX, asset.unknown58);
		walk.asset(ASSET_TYPE_VFX, asset.unknown60);
		walk.asset(ASSET_TYPE_VFX, asset.unknown68);
		walk.asset(ASSET_TYPE_VFX, asset.unknown70);
		walk.asset(ASSET_TYPE_VFX, asset.unknown78);
		walk.asset(ASSET_TYPE_VFX, asset.unknown80);
	}

	template class walked_asset<tracker_footstep_fx, TrackerFootstepFx, ASSET_TYPE_TRACKERFOOTSTEPFX>;

	template <typename Walk>
	void player_spawn_influencer::walk(Walk, PlayerSpawnInfluencer&)
	{
	}

	template class walked_asset<player_spawn_influencer, PlayerSpawnInfluencer, ASSET_TYPE_PLAYERSPAWNINFLUENCER>;

	template <typename Walk>
	void map_info::walk(Walk walk, MapInfo& asset)
	{
		walk.keyed_string(asset.mapName);
		walk.keyed_string(asset.gameTypes);
		walk.keyed_string(asset.scriptFolder);
		walk.keyed_string(asset.unknown20);
		walk.keyed_string(asset.constBaselines);
		walk.keyed_string(asset.loadingImage);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
		walk.keyed_string(asset.previewImage);
		walk.keyed_string(asset.unknown48);
		if (const auto values98 = walk.array(asset.unknown98, asset.unknown90, 7))
		{
			for (auto i98 = 0u; i98 < asset.unknown90; i98++)
			{
				auto& value98 = asset.unknown98[i98];
				walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, value98.unknown8);
			}
		}
		if (const auto valuesA8 = walk.array(asset.unknownA8, asset.unknownA0, 7))
		{
			for (auto iA8 = 0u; iA8 < asset.unknownA0; iA8++)
			{
				auto& valueA8 = asset.unknownA8[iA8];
				if (const auto values10_1 = walk.array(valueA8.unknown10, valueA8.unknown8, 7))
				{
					for (auto i10_1 = 0u; i10_1 < valueA8.unknown8; i10_1++)
					{
						auto& value10_1 = valueA8.unknown10[i10_1];
						walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, value10_1.unknown8);
					}
				}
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
		walk.keyed_string(asset.unknown8);
		walk.keyed_string(asset.unknown10);
		walk.keyed_string(asset.unknown18);
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown20);
		walk.keyed_string(asset.unknown28);
		walk.keyed_string(asset.unknown30);
		walk.keyed_string(asset.unknown38);
		walk.keyed_string(asset.unknown40);
		walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, asset.unknown58);
		if (const auto values68 = walk.array(asset.unknown68, asset.unknown60, 7))
		{
			for (auto i68 = 0u; i68 < asset.unknown60; i68++)
			{
				auto& value68 = asset.unknown68[i68];
				walk.asset(ASSET_TYPE_PLAYERSPAWNSETTINGS, value68.unknown10);
			}
		}
		walk.array(asset.unknown78, asset.unknown80, 3);
		walk_bundle_data(walk, asset.unknown1E0);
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
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value8.unknown0);
			}
		}
	}

	template class walked_asset<ai_shoot_styles_list, AIShootStylesList, ASSET_TYPE_AISHOOTSTYLESLIST>;

	template <typename Walk>
	void operator_list::walk(Walk walk, OperatorList& asset)
	{
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown18, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown18; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.asset(ASSET_TYPE_OPERATOR, value20.unknown0);
			}
		}
		walk_bundle_data(walk, asset.unknown28);
	}

	template class walked_asset<operator_list, OperatorList, ASSET_TYPE_OPERATORLIST>;

	template <typename Walk>
	void conversation::walk(Walk walk, Conversation& asset)
	{
		if (const auto values28 = walk.array(asset.unknown28, asset.unknown20, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknown20; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				walk.array(value28.unknown10, value28.unknown26, 1);
			}
		}
		walk.array(asset.unknown8, asset.unknown22, 3);
	}

	template class walked_asset<conversation, Conversation, ASSET_TYPE_CONVERSATION>;

	template <typename Walk>
	void dismemberment::walk(Walk walk, Dismemberment& asset) // sub_286B390
	{
		if (const auto parts = walk.keyed(asset.parts, asset.numParts, 7))
		{
			for (auto i = 0u; i < asset.numParts; i++)
			{
				if (const auto effects = walk.keyed(parts[i].effects, parts[i].numEffects, 7))
				{
					for (auto j = 0u; j < parts[i].numEffects; j++)
					{
						walk.asset(ASSET_TYPE_VFX, effects[j].unknown28);
						walk.asset(ASSET_TYPE_VFX, effects[j].unknown30);
					}
				}
			}
		}

		walk.keyed(asset.unknown10, asset.unknown10Count, 7);
	}

	template class walked_asset<dismemberment, Dismemberment, ASSET_TYPE_DISMEMBERMENT>;

	template <typename Walk>
	void operator_skin::walk(Walk walk, OperatorSkin& asset)
	{
		walk_bundle_data(walk, asset.bundleData); // sub_288D560
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown58);
		walk.keyed_string(asset.unknown60);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown68);
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown70);
		walk.asset(ASSET_TYPE_VFX, asset.unknown78);
	}

	template class walked_asset<operator_skin, OperatorSkin, ASSET_TYPE_OPERATORSKIN>;



	template <typename Walk>
	void weather_volume::walk(Walk walk, WeatherVolume& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.image); // sub_28C1450
	}

	template class walked_asset<weather_volume, WeatherVolume, ASSET_TYPE_WEATHERVOLUME>;

	template <typename Walk>
	void ai_obstacle::walk(Walk walk, AIObstacle& asset)
	{
		if (const auto data = walk.array(asset.data, 1, 7)) // sub_28CC670
		{
			if (const auto shapes = walk.array(data->shapes, data->shapeCount, 7))
			{
				for (auto i = 0u; i < data->shapeCount; i++)
				{
					walk.keyed(shapes[i].points, shapes[i].pointCount, 3);
				}
			}
		}
	}

	template class walked_asset<ai_obstacle, AIObstacle, ASSET_TYPE_AIOBSTACLE>;

	template <typename Walk>
	void char_coll_bounds::walk(Walk, CharCollBounds&) // sub_28645C0
	{
	}

	template class walked_asset<char_coll_bounds, CharCollBounds, ASSET_TYPE_CHARCOLLBOUNDS>;

	template <typename Walk>
	void pbg_post_fx_bundle_nvt::walk(Walk, PBGPostFxBundleNvt&) // sub_28759D0
	{
	}

	template class walked_asset<pbg_post_fx_bundle_nvt, PBGPostFxBundleNvt, ASSET_TYPE_PBGPOSTFXBUNDLENVT>;

	template <typename Walk>
	void weather_tile::walk(Walk walk, WeatherTile& asset) // sub_28C1160
	{
		for (auto& data : asset.data)
		{
			walk.array(data.data, data.size, 0);
		}
	}

	template class walked_asset<weather_tile, WeatherTile, ASSET_TYPE_WEATHERTILE>;

	template <typename Walk>
	void indoor_exclusion_tile::walk(Walk walk, IndoorExclusionTile& asset) // sub_287F250
	{
		walk_data_blob(walk, asset.blob);
		walk.keyed(asset.loadDef.program, (asset.loadDef.flags & SHADER_LOAD_DEF_RESIDENT) ? asset.loadDef.programSize : 0, 127); // sub_28ABCF0
		walk.array(asset.unknown98, asset.unknown98Count, 1);
	}

	template class walked_asset<indoor_exclusion_tile, IndoorExclusionTile, ASSET_TYPE_INDOOREXCLUSIONTILE>;

	template <typename Walk>
	void xanim_tree::walk(Walk walk, XAnimTree& asset) // sub_28C58E0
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
	void localize_asset_entry_dev::walk(Walk walk, LocalizeAssetEntryDev& asset) // sub_2880DB0
	{
		walk.keyed_string(asset.value);
	}

	template class walked_asset<localize_asset_entry_dev, LocalizeAssetEntryDev, ASSET_TYPE_LOCALIZEASSETENTRYDEV>;

	template <typename Walk>
	void xanim_set_parameters::walk(Walk walk, XAnimSetParameters& asset) // sub_28C6240
	{
		walk.asset(ASSET_TYPE_HYPERPOSEASMASSET, asset.hyperPose);
		walk.script_string(asset.unknown24);
		if (const auto entries = walk.array(asset.entries, asset.entryCount, 7))
		{
			for (auto i = 0u; i < asset.entryCount; i++)
			{
				walk.script_string(entries[i].name);
				walk.asset(ASSET_TYPE_HYPERPOSEASMASSET, entries[i].hyperPose);
				walk.script_string(entries[i].unknown24);
			}
		}
	}

	template class walked_asset<xanim_set_parameters, XAnimSetParameters, ASSET_TYPE_XANIMSETPARAMETERS>;

	template <typename Walk>
	void weapon_tunables::walk(Walk walk, WeaponTunables& asset) // sub_28BE750
	{
		if (const auto table = walk.array(asset.table, 1, 7)) // sub_2860130
		{
			walk.array(table->unknown0, table->count, 3);
			walk.array(table->unknown8, table->count, 3);
		}
		for (auto& curve : asset.curves)
		{
			walk.asset(ASSET_TYPE_CURVE, curve);
		}
	}

	template class walked_asset<weapon_tunables, WeaponTunables, ASSET_TYPE_WEAPONTUNABLES>;

	template <typename Walk>
	void reactive_audio_package::walk(Walk, ReactiveAudioPackage&)
	{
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
		walk_asset_array(walk, ASSET_TYPE_STORAGEFILE, asset.storageFiles, asset.numStorageFiles);
	}

	template class walked_asset<object_store_project, ObjectStoreProject, ASSET_TYPE_OBJECTSTOREPROJECT>;

	template <typename Walk>
	void object_store_game_mode::walk(Walk walk, ObjectStoreGameMode& asset)
	{
		walk_storage_file_entries(walk, asset.unknown8, 10); // sub_288BE50
		walk_storage_file_entries(walk, asset.unknown18, asset.unknown10);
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
	void material_flipbook_params::walk(Walk walk, MaterialFlipbookParams& asset) // sub_2885ED0
	{
		if (const auto curves = walk.keyed(asset.curves, asset.curveCount, 7))
		{
			for (auto i = 0u; i < asset.curveCount; i++)
			{
				walk.array(curves[i].keys, curves[i].numKeys, 3);
			}
		}
	}

	template class walked_asset<material_flipbook_params, MaterialFlipbookParams, ASSET_TYPE_MATERIALFLIPBOOKPARAMS>;

	template <typename Walk>
	void material_uv_distortion_params::walk(Walk walk, MaterialUVDistortionParams& asset) // sub_28879D0
	{
		if (const auto curves = walk.keyed(asset.curves, asset.curveCount, 7))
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
		walk.asset(ASSET_TYPE_VFX, asset.unknown10);
		walk.asset(ASSET_TYPE_VFX, asset.unknown18);
		walk.asset(ASSET_TYPE_VFX, asset.unknown120);
		walk.asset(ASSET_TYPE_VFX, asset.unknown128);
		walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, asset.unknown8);
	}

	template class walked_asset<reactive_vfx_package, ReactiveVfxPackage, ASSET_TYPE_REACTIVEVFXPACKAGE>;

	template <typename Walk>
	void attachment_blueprint::walk(Walk walk, AttachmentBlueprint& asset) // sub_285E0E0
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
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown90);
		for (auto& reticle : asset.reticles)
		{
			walk.asset(ASSET_TYPE_RETICLE, reticle);
		}
		for (auto& laser : asset.lasers)
		{
			walk.asset(ASSET_TYPE_LASER, laser);
		}
		for (auto& string : asset.unknownF0)
		{
			walk.keyed_string(string);
		}
		walk.script_string(asset.unknown148);
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.scriptBundle);
		walk_bundle_data(walk, asset.data);
		walk.asset(ASSET_TYPE_WORLDMODELATTACHMENT, asset.worldModelAttachment);
		if (const auto toggles = walk.keyed(asset.boneToggles, asset.boneToggleCount, 7))
		{
			for (auto i = 0u; i < asset.boneToggleCount; i++)
			{
				walk.asset(ASSET_TYPE_BONETOGGLEPARAMS, toggles[i].params);
			}
		}
	}

	template class walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>;

	template <typename Walk>
	void weapon_blueprint::walk(Walk walk, WeaponBlueprint& asset) // sub_28BAF50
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
		walk.keyed_string(asset.unknown188);
		walk.keyed_string(asset.unknown180);
		walk.asset(ASSET_TYPE_CAMO, asset.camo);
		walk_bundle_data(walk, asset.data);
		if (const auto attachments = walk.keyed(asset.extraAttachments, asset.extraAttachmentCount, 7))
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
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown30, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown30; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, value8.unknown0);
			}
		}
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown34, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown34; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_REACTIVEVFXPACKAGE, value10.unknown0);
			}
		}
		if (const auto values18 = walk.array(asset.unknown18, asset.unknown38, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown38; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.asset(ASSET_TYPE_REACTIVEAUDIOPACKAGE, value18.unknown0);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown3C, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown3C; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.asset(ASSET_TYPE_REACTIVEAUDIOPACKAGE, value20.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_FOOTSTEP_VFX, asset.unknown28);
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
		if (const auto values8 = walk.keyed(asset.unknown8, asset.unknown520, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown520; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values8_1 = walk.keyed(value8.unknown8, value8.unknown4, 7))
				{
					for (auto i8_1 = 0u; i8_1 < value8.unknown4; i8_1++)
					{
						auto& value8_1 = value8.unknown8[i8_1];
						walk.keyed_string(value8_1.unknown8);
						walk.asset(ASSET_TYPE_VFX, value8_1.unknown10);
					}
				}
			}
		}
		if (const auto values10 = walk.keyed(asset.unknown10, asset.unknown524, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown524; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.keyed_string(value10.unknown8);
				walk.asset(ASSET_TYPE_VFX, value10.unknown10);
			}
		}
		if (const auto values18 = walk.keyed(asset.unknown18, asset.unknown528, 7))
		{
			for (auto i18 = 0u; i18 < asset.unknown528; i18++)
			{
				auto& value18 = asset.unknown18[i18];
				walk.keyed_string(value18.unknown8);
				walk.asset(ASSET_TYPE_VFX, value18.unknown10);
			}
		}
	}

	template class walked_asset<water_buoyancy, WaterBuoyancy, ASSET_TYPE_WATERBUOYANCY>;

	template <typename Walk>
	void generic_blueprint::walk(Walk walk, GenericBlueprint& asset)
	{
		walk.string(asset.unknown10);
		walk.asset(ASSET_TYPE_GENERICBLUEPRINT, asset.parent);
		if (const auto models = walk.array(asset.models, asset.numModels, 7))
		{
			for (auto i = 0u; i < asset.numModels; i++)
			{
				walk.asset(ASSET_TYPE_XMODEL, models[i].model);
			}
		}
		if (const auto models = walk.array(asset.compositeModels, asset.numCompositeModels, 7))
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
	void pbg_color::walk(Walk, PBGColor&)
	{
	}

	template class walked_asset<pbg_color, PBGColor, ASSET_TYPE_PBGCOLOR>;

	template <typename Walk>
	void download_group_set::walk(Walk walk, DownloadGroupSet& asset)
	{
		walk.array(asset.unknown8, asset.unknown8Count, 7);
		walk.array(asset.unknown10, asset.unknown10Count, 7);
		walk.array(asset.unknown18, asset.unknown18Count, 7);
	}

	template class walked_asset<download_group_set, DownloadGroupSet, ASSET_TYPE_DOWNLOADGROUPSET>;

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
		walk.array(asset.unknownC0, asset.unknownB8, 3);
		walk.array(asset.unknownC8, asset.unknownB8, 0);
		walk.array(asset.unknownD0, asset.unknownB8, 3);
		walk.array(asset.unknown118, asset.unknown110, 3);
		walk.array(asset.unknown120, asset.unknown110, 0);
		walk.array(asset.unknown128, asset.unknown110, 3);
	}

	template class walked_asset<physics_debug_data, PhysicsDebugData, ASSET_TYPE_PHYSICS_DEBUG_DATA>;

	template <typename Walk>
	void pbgbloom::walk(Walk walk, Pbgbloom& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown8);
	}

	template class walked_asset<pbgbloom, Pbgbloom, ASSET_TYPE_PBGBLOOM>;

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
		walk.keyed(asset.unknown18, asset.unknown2C, 7);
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
		walk.keyed(asset.unknown10, asset.unknown8, 7);
	}

	template class walked_asset<xboneset, XBoneSet, ASSET_TYPE_XBONESET>;

	template <typename Walk>
	void radianttelemetry::walk(Walk walk, RadiantTelemetry& asset)
	{
		walk.keyed(asset.unknown10, asset.unknown8, 3);
		walk.keyed(asset.unknown20, asset.unknown18, 3);
		walk.keyed(asset.unknown28, asset.unknown18, 3);
		walk.keyed(asset.unknown38, asset.unknown30, 3);
		walk.keyed(asset.unknown48, asset.unknown40, 3);
		walk.keyed(asset.unknown58, asset.unknown50, 3);
		walk.keyed(asset.unknown68, asset.unknown60, 3);
		walk.keyed(asset.unknown78, asset.unknown70, 0);
		walk.keyed_string(asset.unknown80);
		walk.keyed_string(asset.unknown98);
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
	void globalmaptable::walk(Walk walk, Globalmaptable& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
		walk.array(asset.unknown18, asset.unknown8, 3);
		walk.array(asset.unknown28, asset.unknown20, 7);
	}

	template class walked_asset<globalmaptable, Globalmaptable, ASSET_TYPE_GLOBALMAPTABLE>;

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
	void typeinfo::walk(Walk walk, Typeinfo& asset)
	{
		walk.array(asset.unknown8, asset.unknown10, 7);
	}

	template class walked_asset<typeinfo, Typeinfo, ASSET_TYPE_TYPEINFO>;

	template <typename Walk>
	void operator_asset::walk(Walk walk, Operator& asset)
	{
		if (const auto values30 = walk.array(asset.unknown30, asset.unknown28, 7))
		{
			for (auto i30 = 0u; i30 < asset.unknown28; i30++)
			{
				auto& value30 = asset.unknown30[i30];
				walk.asset(ASSET_TYPE_OPERATORSKIN, value30.unknown0);
			}
		}
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown40);
		walk.keyed_string(asset.unknown48);
		walk.keyed_string(asset.unknown50);
		walk_bundle_data(walk, asset.unknown68);
		walk.asset(ASSET_TYPE_XBONESET, asset.unknown10);
	}

	template class walked_asset<operator_asset, Operator, ASSET_TYPE_OPERATOR>;

	template <typename Walk>
	void socialplayerprofile::walk(Walk walk, Socialplayerprofile& asset)
	{
		if (const auto values10 = walk.keyed(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, value10.unknown0);
			}
		}
		if (const auto values20 = walk.keyed(asset.unknown20, asset.unknown18, 7))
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
	void mldeformer::walk(Walk walk, MLDeformer& asset)
	{
		if (const auto entries = walk.array(asset.unknown8, asset.unknown14, 7))
		{
			for (auto i = 0u; i < asset.unknown14; i++)
			{
				if (const auto entry = walk.array(entries[i], 1, 7)) // sub_28894A0
				{
					walk.array(entry->unknown10, entry->unknown8Count, 3);
					walk_data_blob(walk, entry->blob);
				}
			}
		}
	}

	template class walked_asset<mldeformer, MLDeformer, ASSET_TYPE_MLDEFORMER>;

	template <typename Walk>
	void mldeformerbinding::walk(Walk walk, MLDeformerBinding& asset) // sub_2888F00
	{
		walk.asset(ASSET_TYPE_MLDEFORMER, asset.deformer);
		walk.array(asset.unknown18, asset.unknown18Count, 3);

		if (const auto entries = walk.array(asset.unknown20, asset.unknown20Count, 7))
		{
			for (auto i = 0u; i < asset.unknown20Count; i++)
			{
				walk.array(entries[i], 1, 3);
			}
		}

		walk_data_blob(walk, asset.blob);
		walk.array(asset.unknown50, asset.unknown50Count, 1);
		walk.array(asset.unknown58, asset.unknown58Count, 7);
		walk.array(asset.unknown60, asset.unknown60Count, 7);
	}

	template class walked_asset<mldeformerbinding, MLDeformerBinding, ASSET_TYPE_MLDEFORMERBINDING>;

	template <typename Walk>
	void xanimparammodifier::walk(Walk walk, Xanimparammodifier& asset)
	{
		walk_keyed_curve(walk, asset.unknown10); // sub_28C4BD0
	}

	template class walked_asset<xanimparammodifier, Xanimparammodifier, ASSET_TYPE_XANIMPARAMMODIFIER>;

	template <typename Walk>
	void aispline::walk(Walk walk, Aispline& asset)
	{
		if (const auto values8 = walk.keyed(asset.unknown8, asset.unknown40, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown40; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.script_string(value8.unknown14);
				walk.keyed(value8.unknown0, value8.unknown18, 3);
				walk.keyed(value8.unknown8, value8.unknown1C, 3);
			}
		}
		walk.keyed_string(asset.unknown10);
		if (const auto values20 = walk.keyed(asset.unknown20, asset.unknown44, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown44; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.keyed_string(value20.unknown0);
				walk.keyed(value20.unknown18, value20.unknown10, 3);
			}
		}
		if (const auto values28 = walk.keyed(asset.unknown28, asset.unknown48, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknown48; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				if (const auto values0_1 = walk.keyed(value28.unknown0, value28.unknown10, 7))
				{
					for (auto i0_1 = 0u; i0_1 < value28.unknown10; i0_1++)
					{
						auto& value0_1 = value28.unknown0[i0_1];
						walk.keyed(value0_1.unknown0, value0_1.unknown20, 3);
						walk.keyed(value0_1.unknown8, value0_1.unknown1C, 3);
					}
				}
				if (const auto values8_1 = walk.keyed(value28.unknown8, value28.unknown14, 7))
				{
					for (auto i8_1 = 0u; i8_1 < value28.unknown14; i8_1++)
					{
						auto& value8_1 = value28.unknown8[i8_1];
						walk.keyed(value8_1.unknown0, value8_1.unknown8, 3);
					}
				}
				walk.keyed(value28.unknown18, value28.unknown20, 3);
			}
		}
		walk.keyed(asset.unknown30, asset.unknown4C, 3);
		walk.keyed(asset.unknown38, asset.unknown50, 3);
	}

	template class walked_asset<aispline, Aispline, ASSET_TYPE_AISPLINE>;

	template <typename Walk>
	void emote::walk(Walk walk, Emote& asset)
	{
		walk.asset(ASSET_TYPE_XMODEL, asset.unknown20);
	}

	template class walked_asset<emote, Emote, ASSET_TYPE_EMOTE>;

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
	void vehicleblueprint::walk(Walk walk, VehicleBlueprint& asset)
	{
		walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, asset.unknown8);
		walk.asset(ASSET_TYPE_SCRIPTABLEVARIANT, asset.unknown10);
		walk.asset(ASSET_TYPE_VEHICLETUNABLES, asset.unknown18);
		walk.asset(ASSET_TYPE_SCRIPT_BUNDLE, asset.unknown20);
		walk.asset(ASSET_TYPE_PHYSICSASSET, asset.unknown28);
		walk.asset(ASSET_TYPE_VFX, asset.unknown30);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
	}

	template class walked_asset<vehicleblueprint, VehicleBlueprint, ASSET_TYPE_VEHICLEBLUEPRINT>;

	template <typename Walk>
	void sndtimescale::walk(Walk walk, SndTimescale& asset)
	{
		walk.array(asset.unknown8, asset.unknown10, 3);
	}

	template class walked_asset<sndtimescale, SndTimescale, ASSET_TYPE_SNDTIMESCALE>;

	template <typename Walk>
	void spray::walk(Walk walk, Spray& asset)
	{
		walk.asset(ASSET_TYPE_MATERIAL, asset.unknown8);
		walk_bundle_data(walk, asset.unknown10);
	}

	template class walked_asset<spray, Spray, ASSET_TYPE_SPRAY>;

	template <typename Walk>
	void xanimset::walk(Walk, Xanimset&)
	{
	}

	template class walked_asset<xanimset, Xanimset, ASSET_TYPE_XANIMSET>;

	template <typename Walk>
	void xanimsetstate::walk(Walk, XAnimSetState&)
	{
	}

	template class walked_asset<xanimsetstate, XAnimSetState, ASSET_TYPE_XANIMSETSTATE>;

	template <typename Walk>
	void xanimsetalias::walk(Walk, XAnimSetAlias&)
	{
	}

	template class walked_asset<xanimsetalias, XAnimSetAlias, ASSET_TYPE_XANIMSETALIAS>;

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
		if (const auto values8 = walk.keyed(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				if (const auto values8_1 = walk.keyed(value8.unknown8, value8.unknown10, 7))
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
	void compassdata::walk(Walk walk, CompassData& asset)
	{
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown10);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown18);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown20);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown40);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown48);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown50);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown58);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown60);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown68);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown70);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown78);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown80);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown88);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown90);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown98);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownA0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownA8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownB0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownB8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownC0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownC8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownD0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownD8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownE0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownE8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownF0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknownF8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown100);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown108);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown110);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown118);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown120);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown128);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown130);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown138);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown140);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1A8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1B0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1B8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1C0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1C8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1D0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1D8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1E0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1E8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1F0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown1F8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown200);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown208);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown210);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown218);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown220);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown228);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown230);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown238);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown240);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown248);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown250);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown288);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown290);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown298);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2A0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2A8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2B0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2B8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2C0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2C8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2D0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2D8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2E0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2E8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2F0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown2F8);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown300);
		walk_bundle_data(walk, asset.unknown340);
	}

	template class walked_asset<compassdata, CompassData, ASSET_TYPE_COMPASSDATA>;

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
		walk.asset(ASSET_TYPE_IMPULSEMOTION, asset.unknown40);
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown78, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown78; i10++)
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
		walk_bundle_data(walk, asset.unknown20);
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
		walk.keyed(asset.unknown8, asset.unknown20, 7);
		walk.keyed(asset.unknown10, asset.unknown20, 7);
		walk.keyed_script_strings(asset.unknown18, asset.unknown20);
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
		walk.keyed_string(asset.unknown60);
		walk.keyed_string(asset.unknown68);
		walk.keyed_string(asset.unknown70);
		walk.keyed_string(asset.unknown78);
		walk.keyed_string(asset.unknown80);
		walk_bundle_data(walk, asset.unknownD8);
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
	void ikparameters::walk(Walk, IKParameters&)
	{
	}

	template class walked_asset<ikparameters, IKParameters, ASSET_TYPE_IKPARAMETERS>;

	template <typename Walk>
	void contraildata::walk(Walk walk, Contraildata& asset)
	{
		walk.asset(ASSET_TYPE_VFX, asset.unknown8);
		walk.asset(ASSET_TYPE_VFX, asset.unknown10);
		walk_bundle_data(walk, asset.unknown18);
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
		if (const auto values10 = walk.array(asset.unknown10, asset.unknown18, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown18; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.array(value10.unknown0, value10.unknownA, 7);
			}
		}
		if (const auto values20 = walk.array(asset.unknown20, asset.unknown30, 7))
		{
			for (auto i20 = 0u; i20 < asset.unknown30; i20++)
			{
				auto& value20 = asset.unknown20[i20];
				walk.array(value20.unknown0, value20.unknown30, 1);
				walk.array(value20.unknown8, value20.unknown32, 1);
				walk.array(value20.unknown10, value20.unknown34, 1);
				walk.array(value20.unknown18, value20.unknown34, 1);
				walk.array(value20.unknown20, value20.unknown36, 1);
				walk.array(value20.unknown28, value20.unknown34, 0);
			}
		}
		if (const auto values28 = walk.array(asset.unknown28, asset.unknown32, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknown32; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				walk.asset(ASSET_TYPE_XANIMPARTS, value28.unknown0);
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
	void sndmusicset::walk(Walk walk, SndMusicSet& asset)
	{
		if (const auto values8 = walk.array(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.array(value8.unknown8, value8.unknown3C, 7);
				walk.array(value8.unknown10, value8.unknown3D, 7);
				walk.array(value8.unknown18, value8.unknown3E, 7);
				walk.array(value8.unknown20, value8.unknown3D, 0);
			}
		}
	}

	template class walked_asset<sndmusicset, SndMusicSet, ASSET_TYPE_SNDMUSICSET>;

	template <typename Walk>
	void physicsmateriallibrary::walk(Walk walk, PhysicsMaterialLibrary& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 15);
	}

	template class walked_asset<physicsmateriallibrary, PhysicsMaterialLibrary, ASSET_TYPE_PHYSICSMATERIALLIBRARY>;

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
	void physicsglobaltypecompendium::walk(Walk walk, Physicsglobaltypecompendium& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 15);
	}

	template class walked_asset<physicsglobaltypecompendium, Physicsglobaltypecompendium, ASSET_TYPE_PHYSICSGLOBALTYPECOMPENDIUM>;

	template <typename Walk>
	void impulsemotion::walk(Walk walk, ImpulseMotion& asset)
	{
		walk.asset(ASSET_TYPE_CURVE, asset.unknown48);
		walk.asset(ASSET_TYPE_PERLINNOISE, asset.unknown50);
		walk.asset(ASSET_TYPE_CURVE, asset.unknown88);
		walk.asset(ASSET_TYPE_PERLINNOISE, asset.unknown90);
		walk.asset(ASSET_TYPE_RUMBLE, asset.unknownA0);
		walk.asset(ASSET_TYPE_MATERIALSFXTABLE, asset.unknownA8);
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
	void botbtconstants::walk(Walk walk, BotBtConstants& asset)
	{
		if (const auto values30 = walk.array(asset.unknown30, asset.unknown28, 7))
		{
			for (auto i30 = 0u; i30 < asset.unknown28; i30++)
			{
				auto& value30 = asset.unknown30[i30];
				walk_bundle_data(walk, value30.unknown8);
			}
		}
		if (const auto values40 = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown38; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				walk_bundle_data(walk, value40.unknown10);
			}
		}
		if (const auto values50 = walk.array(asset.unknown50, asset.unknown48, 7))
		{
			for (auto i50 = 0u; i50 < asset.unknown48; i50++)
			{
				auto& value50 = asset.unknown50[i50];
				if (const auto values10_1 = walk.array(value50.unknown10, value50.unknown8, 7))
				{
					for (auto i10_1 = 0u; i10_1 < value50.unknown8; i10_1++)
					{
						auto& value10_1 = value50.unknown10[i10_1];
						walk_bundle_data(walk, value10_1.unknown10);
					}
				}
				walk_bundle_data(walk, value50.unknown18);
			}
		}
		if (const auto values60 = walk.array(asset.unknown60, asset.unknown58, 7))
		{
			for (auto i60 = 0u; i60 < asset.unknown58; i60++)
			{
				auto& value60 = asset.unknown60[i60];
				walk_bundle_data(walk, value60.unknown8);
			}
		}
		if (const auto values70 = walk.array(asset.unknown70, asset.unknown68, 7))
		{
			for (auto i70 = 0u; i70 < asset.unknown68; i70++)
			{
				auto& value70 = asset.unknown70[i70];
				walk_bundle_data(walk, value70.unknown8);
			}
		}
		if (const auto values88 = walk.array(asset.unknown88, asset.unknown80, 7))
		{
			for (auto i88 = 0u; i88 < asset.unknown80; i88++)
			{
				auto& value88 = asset.unknown88[i88];
				walk_bundle_data(walk, value88.unknown8);
			}
		}
		if (const auto values98 = walk.array(asset.unknown98, asset.unknown90, 7))
		{
			for (auto i98 = 0u; i98 < asset.unknown90; i98++)
			{
				auto& value98 = asset.unknown98[i98];
				walk_bundle_data(walk, value98.unknown8);
			}
		}
		if (const auto valuesB8 = walk.array(asset.unknownB8, asset.unknownB0, 7))
		{
			for (auto iB8 = 0u; iB8 < asset.unknownB0; iB8++)
			{
				auto& valueB8 = asset.unknownB8[iB8];
				walk_bundle_data(walk, valueB8.unknown8);
			}
		}
		if (const auto valuesE0 = walk.array(asset.unknownE0, asset.unknownD8, 7))
		{
			for (auto iE0 = 0u; iE0 < asset.unknownD8; iE0++)
			{
				auto& valueE0 = asset.unknownE0[iE0];
				walk_bundle_data(walk, valueE0.unknown8);
			}
		}
		if (const auto values100 = walk.array(asset.unknown100, asset.unknownF8, 7))
		{
			for (auto i100 = 0u; i100 < asset.unknownF8; i100++)
			{
				auto& value100 = asset.unknown100[i100];
				walk_bundle_data(walk, value100.unknown8);
			}
		}
		walk.array(asset.unknown130, asset.unknown128, 7);
		walk.array(asset.unknown140, asset.unknown138, 7);
		if (const auto values158 = walk.array(asset.unknown158, asset.unknown150, 7))
		{
			for (auto i158 = 0u; i158 < asset.unknown150; i158++)
			{
				auto& value158 = asset.unknown158[i158];
				walk_bundle_data(walk, value158.unknown8);
			}
		}
		if (const auto values168 = walk.array(asset.unknown168, asset.unknown160, 7))
		{
			for (auto i168 = 0u; i168 < asset.unknown160; i168++)
			{
				auto& value168 = asset.unknown168[i168];
				walk_bundle_data(walk, value168.unknown8);
			}
		}
		if (const auto values178 = walk.array(asset.unknown178, asset.unknown170, 7))
		{
			for (auto i178 = 0u; i178 < asset.unknown170; i178++)
			{
				auto& value178 = asset.unknown178[i178];
				if (const auto values10_1 = walk.array(value178.unknown10, value178.unknown8, 7))
				{
					for (auto i10_1 = 0u; i10_1 < value178.unknown8; i10_1++)
					{
						auto& value10_1 = value178.unknown10[i10_1];
						walk_bundle_data(walk, value10_1.unknown10);
					}
				}
				walk_bundle_data(walk, value178.unknown18);
			}
		}
		if (const auto values188 = walk.array(asset.unknown188, asset.unknown180, 7))
		{
			for (auto i188 = 0u; i188 < asset.unknown180; i188++)
			{
				auto& value188 = asset.unknown188[i188];
				walk_bundle_data(walk, value188.unknown8);
			}
		}
		if (const auto values198 = walk.array(asset.unknown198, asset.unknown190, 7))
		{
			for (auto i198 = 0u; i198 < asset.unknown190; i198++)
			{
				auto& value198 = asset.unknown198[i198];
				walk_bundle_data(walk, value198.unknown8);
			}
		}
		if (const auto values1B0 = walk.array(asset.unknown1B0, asset.unknown1A8, 7))
		{
			for (auto i1B0 = 0u; i1B0 < asset.unknown1A8; i1B0++)
			{
				auto& value1B0 = asset.unknown1B0[i1B0];
				walk_bundle_data(walk, value1B0.unknown8);
			}
		}
		if (const auto values1D0 = walk.array(asset.unknown1D0, asset.unknown1C8, 7))
		{
			for (auto i1D0 = 0u; i1D0 < asset.unknown1C8; i1D0++)
			{
				auto& value1D0 = asset.unknown1D0[i1D0];
				walk_bundle_data(walk, value1D0.unknown8);
			}
		}
		if (const auto values1F0 = walk.array(asset.unknown1F0, asset.unknown1E8, 7))
		{
			for (auto i1F0 = 0u; i1F0 < asset.unknown1E8; i1F0++)
			{
				auto& value1F0 = asset.unknown1F0[i1F0];
				walk_bundle_data(walk, value1F0.unknown8);
			}
		}
		if (const auto values208 = walk.array(asset.unknown208, asset.unknown200, 7))
		{
			for (auto i208 = 0u; i208 < asset.unknown200; i208++)
			{
				auto& value208 = asset.unknown208[i208];
				walk_bundle_data(walk, value208.unknown8);
			}
		}
		if (const auto values218 = walk.array(asset.unknown218, asset.unknown210, 7))
		{
			for (auto i218 = 0u; i218 < asset.unknown210; i218++)
			{
				auto& value218 = asset.unknown218[i218];
				walk_bundle_data(walk, value218.unknown8);
			}
		}
		if (const auto values228 = walk.array(asset.unknown228, asset.unknown220, 7))
		{
			for (auto i228 = 0u; i228 < asset.unknown220; i228++)
			{
				auto& value228 = asset.unknown228[i228];
				walk_bundle_data(walk, value228.unknown8);
			}
		}
		walk.array(asset.unknown240, asset.unknown238, 7);
		if (const auto values250 = walk.array(asset.unknown250, asset.unknown248, 7))
		{
			for (auto i250 = 0u; i250 < asset.unknown248; i250++)
			{
				auto& value250 = asset.unknown250[i250];
				walk_bundle_data(walk, value250.unknown8);
			}
		}
		if (const auto values260 = walk.array(asset.unknown260, asset.unknown258, 7))
		{
			for (auto i260 = 0u; i260 < asset.unknown258; i260++)
			{
				auto& value260 = asset.unknown260[i260];
				walk_bundle_data(walk, value260.unknown8);
			}
		}
		if (const auto values270 = walk.array(asset.unknown270, asset.unknown268, 7))
		{
			for (auto i270 = 0u; i270 < asset.unknown268; i270++)
			{
				auto& value270 = asset.unknown270[i270];
				walk_bundle_data(walk, value270.unknown8);
			}
		}
		if (const auto values280 = walk.array(asset.unknown280, asset.unknown278, 7))
		{
			for (auto i280 = 0u; i280 < asset.unknown278; i280++)
			{
				auto& value280 = asset.unknown280[i280];
				walk_bundle_data(walk, value280.unknown8);
			}
		}
		if (const auto values290 = walk.array(asset.unknown290, asset.unknown288, 7))
		{
			for (auto i290 = 0u; i290 < asset.unknown288; i290++)
			{
				auto& value290 = asset.unknown290[i290];
				walk_bundle_data(walk, value290.unknown8);
			}
		}
		if (const auto values2A0 = walk.array(asset.unknown2A0, asset.unknown298, 7))
		{
			for (auto i2A0 = 0u; i2A0 < asset.unknown298; i2A0++)
			{
				auto& value2A0 = asset.unknown2A0[i2A0];
				walk_bundle_data(walk, value2A0.unknown8);
			}
		}
		if (const auto values2B0 = walk.array(asset.unknown2B0, asset.unknown2A8, 7))
		{
			for (auto i2B0 = 0u; i2B0 < asset.unknown2A8; i2B0++)
			{
				auto& value2B0 = asset.unknown2B0[i2B0];
				walk_bundle_data(walk, value2B0.unknown8);
			}
		}
		if (const auto values2C0 = walk.array(asset.unknown2C0, asset.unknown2B8, 7))
		{
			for (auto i2C0 = 0u; i2C0 < asset.unknown2B8; i2C0++)
			{
				auto& value2C0 = asset.unknown2C0[i2C0];
				walk_bundle_data(walk, value2C0.unknown8);
			}
		}
		if (const auto values2D0 = walk.array(asset.unknown2D0, asset.unknown2C8, 7))
		{
			for (auto i2D0 = 0u; i2D0 < asset.unknown2C8; i2D0++)
			{
				auto& value2D0 = asset.unknown2D0[i2D0];
				walk_bundle_data(walk, value2D0.unknown8);
			}
		}
		if (const auto values2E0 = walk.array(asset.unknown2E0, asset.unknown2D8, 7))
		{
			for (auto i2E0 = 0u; i2E0 < asset.unknown2D8; i2E0++)
			{
				auto& value2E0 = asset.unknown2E0[i2E0];
				walk_bundle_data(walk, value2E0.unknown8);
			}
		}
		if (const auto values2F0 = walk.array(asset.unknown2F0, asset.unknown2E8, 7))
		{
			for (auto i2F0 = 0u; i2F0 < asset.unknown2E8; i2F0++)
			{
				auto& value2F0 = asset.unknown2F0[i2F0];
				walk_bundle_data(walk, value2F0.unknown8);
			}
		}
		if (const auto values300 = walk.array(asset.unknown300, asset.unknown2F8, 7))
		{
			for (auto i300 = 0u; i300 < asset.unknown2F8; i300++)
			{
				auto& value300 = asset.unknown300[i300];
				walk_bundle_data(walk, value300.unknown8);
			}
		}
		walk.array(asset.unknown310, asset.unknown308, 3);
		if (const auto values338 = walk.array(asset.unknown338, asset.unknown330, 7))
		{
			for (auto i338 = 0u; i338 < asset.unknown330; i338++)
			{
				auto& value338 = asset.unknown338[i338];
				walk_bundle_data(walk, value338.unknown8);
			}
		}
		if (const auto values348 = walk.array(asset.unknown348, asset.unknown340, 7))
		{
			for (auto i348 = 0u; i348 < asset.unknown340; i348++)
			{
				auto& value348 = asset.unknown348[i348];
				walk_bundle_data(walk, value348.unknown8);
			}
		}
		if (const auto values358 = walk.array(asset.unknown358, asset.unknown350, 7))
		{
			for (auto i358 = 0u; i358 < asset.unknown350; i358++)
			{
				auto& value358 = asset.unknown358[i358];
				walk_bundle_data(walk, value358.unknown8);
			}
		}
		if (const auto values370 = walk.array(asset.unknown370, asset.unknown368, 7))
		{
			for (auto i370 = 0u; i370 < asset.unknown368; i370++)
			{
				auto& value370 = asset.unknown370[i370];
				walk_bundle_data(walk, value370.unknown8);
			}
		}
		walk.array(asset.unknown3B8, asset.unknown3B0, 3);
		walk.array(asset.unknown3C8, asset.unknown3C0, 3);
		walk_bundle_data(walk, asset.unknown3D0);
	}

	template class walked_asset<botbtconstants, BotBtConstants, ASSET_TYPE_BOTBTCONSTANTS>;

	template <typename Walk>
	void dismembermenttype::walk(Walk walk, DismembermentType& asset)
	{
		if (const auto values8 = walk.keyed(asset.unknown8, asset.unknown10, 7))
		{
			for (auto i8 = 0u; i8 < asset.unknown10; i8++)
			{
				auto& value8 = asset.unknown8[i8];
				walk.asset(ASSET_TYPE_VFX, value8.unknown28);
				walk.asset(ASSET_TYPE_VFX, value8.unknown30);
				walk.asset(ASSET_TYPE_VFX, value8.unknown38);
				walk.asset(ASSET_TYPE_VFX, value8.unknown40);
			}
		}
	}

	template class walked_asset<dismembermenttype, DismembermentType, ASSET_TYPE_DISMEMBERMENTTYPE>;

	template <typename Walk>
	void deatheffect::walk(Walk walk, DeathEffect& asset)
	{
		if (const auto values28 = walk.array(asset.unknown28, asset.unknown20, 7))
		{
			for (auto i28 = 0u; i28 < asset.unknown20; i28++)
			{
				auto& value28 = asset.unknown28[i28];
				walk.asset(ASSET_TYPE_DISMEMBERMENTTYPE, value28.unknown8);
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
			}
		}
		walk.array(asset.unknown10, asset.unknown18, 7);
	}

	template class walked_asset<weaponsndreflectionzone, WeaponSndReflectionZone, ASSET_TYPE_WEAPONSNDREFLECTIONZONE>;

	template <typename Walk>
	void weaponsndreflections::walk(Walk walk, Weaponsndreflections& asset)
	{
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown8);
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown10);
		walk.asset(ASSET_TYPE_SOUND_BANK_TRANSIENT, asset.unknown18);
	}

	template class walked_asset<weaponsndreflections, Weaponsndreflections, ASSET_TYPE_WEAPONSNDREFLECTIONS>;

	template <typename Walk>
	void objectstoreddlconfig::walk(Walk walk, ObjectStoreDDLConfig& asset)
	{
		if (const auto values10 = walk.keyed(asset.unknown10, asset.unknown8, 7))
		{
			for (auto i10 = 0u; i10 < asset.unknown8; i10++)
			{
				auto& value10 = asset.unknown10[i10];
				walk.keyed_string(value10.unknown0);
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
	void unlockfeedconfig::walk(Walk walk, Unlockfeedconfig& asset)
	{
		walk_bundle_data(walk, asset.unknown8);
		walk.array(asset.unknown30, asset.unknown28, 7);
		if (const auto values40 = walk.array(asset.unknown40, asset.unknown38, 7))
		{
			for (auto i40 = 0u; i40 < asset.unknown38; i40++)
			{
				auto& value40 = asset.unknown40[i40];
				walk.keyed_string(value40.unknown0);
			}
		}
		walk.array(asset.unknown50, asset.unknown48, 7);
		walk.array(asset.unknown60, asset.unknown58, 3);
		walk.array(asset.unknown70, asset.unknown68, 7);
		walk.array(asset.unknown80, asset.unknown78, 7);
	}

	template class walked_asset<unlockfeedconfig, Unlockfeedconfig, ASSET_TYPE_UNLOCKFEEDCONFIG>;

	template <typename Walk>
	void cinematicscene::walk(Walk, Cinematicscene&)
	{
	}

	template class walked_asset<cinematicscene, Cinematicscene, ASSET_TYPE_CINEMATICSCENE>;

	template <typename Walk>
	void customdamagepattern::walk(Walk walk, CustomDamagePattern& asset)
	{
		walk.keyed(asset.unknown10, asset.unknown8, 3);
	}

	template class walked_asset<customdamagepattern, CustomDamagePattern, ASSET_TYPE_CUSTOMDAMAGEPATTERN>;

	template <typename Walk>
	void objective::walk(Walk walk, Objective& asset)
	{
		walk_bundle_data(walk, asset.unknown0);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown28);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown30);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown38);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown40);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown48);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown50);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown58);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown60);
		walk.asset(ASSET_TYPE_IMAGE, asset.unknown68);
		walk.asset(ASSET_TYPE_CALLOUTMARKERPING, asset.unknownA0);
	}

	template class walked_global_asset<objective, Objective, ASSET_TYPE_OBJECTIVE>;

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
		walk.asset(ASSET_TYPE_HYPERPOSE, asset.unknown18);
	}

	template class walked_asset<hyperposeasmasset, HyperPoseAsmAsset, ASSET_TYPE_HYPERPOSEASMASSET>;

	template <typename Walk>
	void bulletpenetrationset::walk(Walk, BulletPenetrationSet&)
	{
	}

	template class walked_asset<bulletpenetrationset, BulletPenetrationSet, ASSET_TYPE_BULLETPENETRATIONSET>;

	template <typename Walk>
	void lensflare::walk(Walk, LensFlare&)
	{
	}

	template class walked_asset<lensflare, LensFlare, ASSET_TYPE_LENSFLARE>;

	template <typename Walk>
	void assetstreamcollection::walk(Walk walk, Assetstreamcollection& asset)
	{
		walk.keyed(asset.unknown8, asset.unknown18, 7);
		walk.keyed(asset.unknown10, asset.unknown1C, 7);
	}

	template class walked_asset<assetstreamcollection, Assetstreamcollection, ASSET_TYPE_ASSETSTREAMCOLLECTION>;

	template <typename Walk>
	void sndvolmod::walk(Walk, Sndvolmod&)
	{
	}

	template class walked_asset<sndvolmod, Sndvolmod, ASSET_TYPE_SNDVOLMOD>;

	template <typename Walk>
	void importsettingconfig::walk(Walk walk, ImportSettingConfig& asset)
	{
		walk.array(asset.unknown10, asset.unknown8, 7);
	}

	template class walked_asset<importsettingconfig, ImportSettingConfig, ASSET_TYPE_IMPORTSETTINGCONFIG>;

	template <typename Walk>
	void omnvar::walk(Walk, Omnvar&)
	{
	}

	template class walked_asset<omnvar, Omnvar, ASSET_TYPE_OMNVAR>;

	template <typename Walk>
	void whizbysfx::walk(Walk, WhizbySfx&)
	{
	}

	template class walked_asset<whizbysfx, WhizbySfx, ASSET_TYPE_WHIZBYSFX>;

	namespace
	{
		template <typename Walk>
		void walk_ecs_nodes(Walk& walk, EcsAssetNode*& field, const std::size_t count) // sub_286C510
		{
			const auto nodes = walk.array(field, count, 7);
			if (!nodes)
			{
				return;
			}

			for (std::size_t i = 0; i < count; i++)
			{
				if (const auto data = walk.array(nodes[i].data, nodes[i].numData, 7))
				{
					for (std::size_t j = 0; j < nodes[i].numData; j++)
					{
						const auto [size, alignment] = ecs_data_layout(data[j].type); // sub_286C3A0
						if (size)
						{
							walk.array(data[j].data, size, alignment);
						}
					}
				}

				walk_ecs_nodes(walk, nodes[i].nodes, nodes[i].numNodes);
			}
		}
	}

	template <typename Walk>
	void ecs_asset::walk(Walk walk, EcsAsset& asset)
	{
		walk_ecs_nodes(walk, asset.nodes, asset.numNodes);
	}

	template class walked_asset<ecs_asset, EcsAsset, ASSET_TYPE_ECSASSET>;

	template <typename Walk>
	void pose_matching_transition_set::walk(Walk walk, PoseMatchingTransitionSet& asset) // sub_28972D0
	{
		walk.array(asset.unknown8, asset.unknown28, 7);
		walk.array(asset.unknown10, asset.unknown28, 1);
		if (const auto transitions = walk.array(asset.unknown18, asset.unknown2A, 7))
		{
			for (auto i = 0u; i < asset.unknown2A; i++)
			{
				walk.array(transitions[i].unknown8, transitions[i].unknown28, 7);
				walk.array(transitions[i].unknown10, asset.unknown28, 3);
				walk.array(transitions[i].unknown20, transitions[i].unknown18, 0);
			}
		}

		if (const auto transitions = walk.array(asset.unknown20, asset.unknown2C, 7))
		{
			for (auto i = 0u; i < asset.unknown2C; i++)
			{
				walk.array(transitions[i].unknown8, asset.unknown28, 3);
				walk.array(transitions[i].unknown18, transitions[i].unknown10, 0);
			}
		}
	}

	template class walked_asset<pose_matching_transition_set, PoseMatchingTransitionSet, ASSET_TYPE_POSEMATCHINGTRANSITIONSET>;

	template <typename Walk>
	void ml_model::walk(Walk walk, MLModel& asset) // sub_2881D50
	{
		if (asset.type == 0)
		{
			walk.array(asset.data, asset.dataSize, 0);
		}
		else if (asset.type == 1)
		{
			if (const auto parts = walk.array(asset.parts, asset.dataSize, 7))
			{
				for (auto i = 0ull; i < asset.dataSize; i++)
				{
					walk.array(parts[i].unknown20, parts[i].unknown18, 0);
				}
			}
		}
	}

	template class walked_asset<ml_model, MLModel, ASSET_TYPE_MLMODEL>;
}
