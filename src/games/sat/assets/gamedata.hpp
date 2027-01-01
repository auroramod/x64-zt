#pragma once
#include "../sat.hpp"

namespace zonetool::sat
{
	class weapon_accuracy : public walked_asset<weapon_accuracy, WeaponAccuracy, ASSET_TYPE_WEAPONACCURACY>
	{
	public:
		static constexpr auto folder = "weaponaccuracy";
		static constexpr auto extension = ".weaponaccuracyb";

		template <typename Walk>
		static void walk(Walk walk, WeaponAccuracy& asset);
	};

	extern template class walked_asset<weapon_accuracy, WeaponAccuracy, ASSET_TYPE_WEAPONACCURACY>;

	class weapon_trigger : public walked_asset<weapon_trigger, WeaponTrigger, ASSET_TYPE_WEAPONTRIGGER>
	{
	public:
		static constexpr auto folder = "weapontrigger";
		static constexpr auto extension = ".weapontriggerb";

		template <typename Walk>
		static void walk(Walk walk, WeaponTrigger& asset);
	};

	extern template class walked_asset<weapon_trigger, WeaponTrigger, ASSET_TYPE_WEAPONTRIGGER>;

	class codcaster_data : public walked_asset<codcaster_data, CodcasterData, ASSET_TYPE_CODCASTERDATA>
	{
	public:
		static constexpr auto folder = "codcasterdata";
		static constexpr auto extension = ".codcasterdatab";

		template <typename Walk>
		static void walk(Walk walk, CodcasterData& asset);
	};

	extern template class walked_asset<codcaster_data, CodcasterData, ASSET_TYPE_CODCASTERDATA>;

	class light_state : public walked_asset<light_state, LightState, ASSET_TYPE_LIGHTSTATE>
	{
	public:
		static constexpr auto folder = "lightstate";
		static constexpr auto extension = ".lightstateb";

		template <typename Walk>
		static void walk(Walk walk, LightState& asset);
	};

	extern template class walked_asset<light_state, LightState, ASSET_TYPE_LIGHTSTATE>;

	class ai_interaction : public walked_asset<ai_interaction, AIInteraction, ASSET_TYPE_AI_INTERACTION>
	{
	public:
		static constexpr auto folder = "aiinteraction";
		static constexpr auto extension = ".aiinteractionb";

		template <typename Walk>
		static void walk(Walk walk, AIInteraction& asset);
	};

	extern template class walked_asset<ai_interaction, AIInteraction, ASSET_TYPE_AI_INTERACTION>;

	class objective_data : public walked_asset<objective_data, ObjectiveData, ASSET_TYPE_OBJECTIVEDATA>
	{
	public:
		static constexpr auto folder = "objectivedata";
		static constexpr auto extension = ".objectivedatab";

		template <typename Walk>
		static void walk(Walk walk, ObjectiveData& asset);
	};

	extern template class walked_asset<objective_data, ObjectiveData, ASSET_TYPE_OBJECTIVEDATA>;

	class font : public walked_asset<font, Font, ASSET_TYPE_FONT>
	{
	public:
		static constexpr auto folder = "font";
		static constexpr auto extension = ".fontb";

		template <typename Walk>
		static void walk(Walk walk, Font& asset);
	};

	extern template class walked_asset<font, Font, ASSET_TYPE_FONT>;

	class motion_matching_features : public walked_asset<motion_matching_features, MotionMatchingFeatures, ASSET_TYPE_MOTIONMATCHINGFEATURES>
	{
	public:
		static constexpr auto folder = "motionmatchingfeatures";
		static constexpr auto extension = ".motionmatchingfeaturesb";

		template <typename Walk>
		static void walk(Walk walk, MotionMatchingFeatures& asset);
	};

	extern template class walked_asset<motion_matching_features, MotionMatchingFeatures, ASSET_TYPE_MOTIONMATCHINGFEATURES>;

	class motion_matching_set : public walked_asset<motion_matching_set, MotionMatchingSet, ASSET_TYPE_MOTIONMATCHINGSET>
	{
	public:
		static constexpr auto folder = "motionmatchingset";
		static constexpr auto extension = ".motionmatchingsetb";

		template <typename Walk>
		static void walk(Walk walk, MotionMatchingSet& asset);
	};

	extern template class walked_asset<motion_matching_set, MotionMatchingSet, ASSET_TYPE_MOTIONMATCHINGSET>;

	class game_type_stat_data : public walked_asset<game_type_stat_data, GameTypeStatData, ASSET_TYPE_GAMETYPESTATDATA>
	{
	public:
		static constexpr auto folder = "gametypestatdata";
		static constexpr auto extension = ".gametypestatdatab";

		template <typename Walk>
		static void walk(Walk walk, GameTypeStatData& asset);
	};

	extern template class walked_asset<game_type_stat_data, GameTypeStatData, ASSET_TYPE_GAMETYPESTATDATA>;

	class font_icon : public walked_asset<font_icon, FontIcon, ASSET_TYPE_FONTICON>
	{
	public:
		static constexpr auto folder = "fonticon";
		static constexpr auto extension = ".fonticonb";

		template <typename Walk>
		static void walk(Walk walk, FontIcon& asset);
	};

	extern template class walked_asset<font_icon, FontIcon, ASSET_TYPE_FONTICON>;

	class callout_marker_ping_wheel : public walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>
	{
	public:
		static constexpr auto folder = "calloutmarkerpingwheel";
		static constexpr auto extension = ".calloutmarkerpingwheelb";

		template <typename Walk>
		static void walk(Walk walk, CalloutMarkerPingWheel& asset);
	};

	extern template class walked_asset<callout_marker_ping_wheel, CalloutMarkerPingWheel, ASSET_TYPE_CALLOUTMARKERPINGWHEEL>;

	class ziv_art : public walked_asset<ziv_art, ZivArt, ASSET_TYPE_ZIVART>
	{
	public:
		static constexpr auto folder = "zivart";
		static constexpr auto extension = ".zivartb";

		template <typename Walk>
		static void walk(Walk walk, ZivArt& asset);
	};

	extern template class walked_asset<ziv_art, ZivArt, ASSET_TYPE_ZIVART>;

	class achievement : public walked_asset<achievement, Achievement, ASSET_TYPE_ACHIEVEMENT>
	{
	public:
		static constexpr auto folder = "achievement";
		static constexpr auto extension = ".achievementb";

		template <typename Walk>
		static void walk(Walk walk, Achievement& asset);
	};

	extern template class walked_asset<achievement, Achievement, ASSET_TYPE_ACHIEVEMENT>;

	class achievement_list : public walked_asset<achievement_list, AchievementList, ASSET_TYPE_ACHIEVEMENTLIST>
	{
	public:
		static constexpr auto folder = "achievementlist";
		static constexpr auto extension = ".achievementlistb";

		template <typename Walk>
		static void walk(Walk walk, AchievementList& asset);
	};

	extern template class walked_asset<achievement_list, AchievementList, ASSET_TYPE_ACHIEVEMENTLIST>;

	class league_play_seasons : public walked_asset<league_play_seasons, LeaguePlaySeasons, ASSET_TYPE_LEAGUEPLAYSEASONS>
	{
	public:
		static constexpr auto folder = "leagueplayseasons";
		static constexpr auto extension = ".leagueplayseasonsb";

		template <typename Walk>
		static void walk(Walk walk, LeaguePlaySeasons& asset);
	};

	extern template class walked_asset<league_play_seasons, LeaguePlaySeasons, ASSET_TYPE_LEAGUEPLAYSEASONS>;

	class callout_marker_ping_metadata : public walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>
	{
	public:
		static constexpr auto folder = "calloutmarkerpingmetadata";
		static constexpr auto extension = ".calloutmarkerpingmetadatab";

		template <typename Walk>
		static void walk(Walk walk, CalloutMarkerPingMetadata& asset);
	};

	extern template class walked_asset<callout_marker_ping_metadata, CalloutMarkerPingMetadata, ASSET_TYPE_CALLOUTMARKERPINGMETADATA>;

	class game_mode_def : public walked_asset<game_mode_def, GameMode, ASSET_TYPE_GAMEMODE>
	{
	public:
		static constexpr auto folder = "gamemode";
		static constexpr auto extension = ".gamemodeb";

		template <typename Walk>
		static void walk(Walk walk, GameMode& asset);
	};

	extern template class walked_asset<game_mode_def, GameMode, ASSET_TYPE_GAMEMODE>;

	class project : public walked_asset<project, Project, ASSET_TYPE_PROJECT>
	{
	public:
		static constexpr auto folder = "project";
		static constexpr auto extension = ".projectb";

		template <typename Walk>
		static void walk(Walk walk, Project& asset);
	};

	extern template class walked_asset<project, Project, ASSET_TYPE_PROJECT>;

	class project_table : public walked_asset<project_table, ProjectTable, ASSET_TYPE_PROJECTTABLE>
	{
	public:
		static constexpr auto folder = "projecttable";
		static constexpr auto extension = ".projecttableb";

		template <typename Walk>
		static void walk(Walk walk, ProjectTable& asset);
	};

	extern template class walked_asset<project_table, ProjectTable, ASSET_TYPE_PROJECTTABLE>;

	class audio_visualizer : public walked_asset<audio_visualizer, AudioVisualizer, ASSET_TYPE_AUDIOVISUALIZER>
	{
	public:
		static constexpr auto folder = "audiovisualizer";
		static constexpr auto extension = ".audiovisualizerb";

		template <typename Walk>
		static void walk(Walk walk, AudioVisualizer& asset);
	};

	extern template class walked_asset<audio_visualizer, AudioVisualizer, ASSET_TYPE_AUDIOVISUALIZER>;

	class name_plate_settings : public walked_asset<name_plate_settings, NamePlateSettings, ASSET_TYPE_NAMEPLATESETTINGS>
	{
	public:
		static constexpr auto folder = "nameplatesettings";
		static constexpr auto extension = ".nameplatesettingsb";

		template <typename Walk>
		static void walk(Walk walk, NamePlateSettings& asset);
	};

	extern template class walked_asset<name_plate_settings, NamePlateSettings, ASSET_TYPE_NAMEPLATESETTINGS>;

	class reactive_audio_params : public walked_asset<reactive_audio_params, ReactiveAudioParams, ASSET_TYPE_REACTIVEAUDIOPARAMS>
	{
	public:
		static constexpr auto folder = "reactiveaudioparams";
		static constexpr auto extension = ".reactiveaudioparamsb";

		template <typename Walk>
		static void walk(Walk walk, ReactiveAudioParams& asset);
	};

	extern template class walked_asset<reactive_audio_params, ReactiveAudioParams, ASSET_TYPE_REACTIVEAUDIOPARAMS>;

	class impact_sfx_table : public walked_asset<impact_sfx_table, ImpactSfxTable, ASSET_TYPE_IMPACTSFXTABLE>
	{
	public:
		static constexpr auto folder = "impactsfxtable";
		static constexpr auto extension = ".impactsfxtableb";

		template <typename Walk>
		static void walk(Walk walk, ImpactSfxTable& asset);
	};

	extern template class walked_asset<impact_sfx_table, ImpactSfxTable, ASSET_TYPE_IMPACTSFXTABLE>;

	class snd_table : public walked_asset<snd_table, SndTable, ASSET_TYPE_SNDTABLE>
	{
	public:
		static constexpr auto folder = "sndtable";
		static constexpr auto extension = ".sndtableb";

		template <typename Walk>
		static void walk(Walk walk, SndTable& asset);
	};

	extern template class walked_asset<snd_table, SndTable, ASSET_TYPE_SNDTABLE>;

	class equipment_sfx : public walked_asset<equipment_sfx, EquipmentSfx, ASSET_TYPE_EQUIPMENTSFX>
	{
	public:
		static constexpr auto folder = "equipmentsfx";
		static constexpr auto extension = ".equipmentsfxb";

		template <typename Walk>
		static void walk(Walk walk, EquipmentSfx& asset);
	};

	extern template class walked_asset<equipment_sfx, EquipmentSfx, ASSET_TYPE_EQUIPMENTSFX>;

	class shock : public walked_asset<shock, Shock, ASSET_TYPE_SHOCK>
	{
	public:
		static constexpr auto folder = "shock";
		static constexpr auto extension = ".shockb";

		template <typename Walk>
		static void walk(Walk walk, Shock& asset);
	};

	extern template class walked_asset<shock, Shock, ASSET_TYPE_SHOCK>;

	class storage_file : public walked_asset<storage_file, StorageFile, ASSET_TYPE_STORAGEFILE>
	{
	public:
		static constexpr auto folder = "storagefile";
		static constexpr auto extension = ".storagefileb";

		template <typename Walk>
		static void walk(Walk walk, StorageFile& asset);
	};

	extern template class walked_asset<storage_file, StorageFile, ASSET_TYPE_STORAGEFILE>;

	class tracker_footstep_fx : public walked_asset<tracker_footstep_fx, TrackerFootstepFx, ASSET_TYPE_TRACKERFOOTSTEPFX>
	{
	public:
		static constexpr auto folder = "trackerfootstepfx";
		static constexpr auto extension = ".trackerfootstepfxb";

		template <typename Walk>
		static void walk(Walk walk, TrackerFootstepFx& asset);
	};

	extern template class walked_asset<tracker_footstep_fx, TrackerFootstepFx, ASSET_TYPE_TRACKERFOOTSTEPFX>;

	class player_spawn_influencer : public walked_asset<player_spawn_influencer, PlayerSpawnInfluencer, ASSET_TYPE_PLAYERSPAWNINFLUENCER>
	{
	public:
		static constexpr auto folder = "playerspawninfluencer";
		static constexpr auto extension = ".playerspawninfluencerb";

		template <typename Walk>
		static void walk(Walk walk, PlayerSpawnInfluencer& asset);
	};

	extern template class walked_asset<player_spawn_influencer, PlayerSpawnInfluencer, ASSET_TYPE_PLAYERSPAWNINFLUENCER>;

	class map_info : public walked_asset<map_info, MapInfo, ASSET_TYPE_MAPINFO>
	{
	public:
		static constexpr auto folder = "mapinfo";
		static constexpr auto extension = ".mapinfob";

		template <typename Walk>
		static void walk(Walk walk, MapInfo& asset);
	};

	extern template class walked_asset<map_info, MapInfo, ASSET_TYPE_MAPINFO>;

	class map_table : public walked_asset<map_table, MapTable, ASSET_TYPE_MAPTABLE>
	{
	public:
		static constexpr auto folder = "maptable";
		static constexpr auto extension = ".maptableb";

		template <typename Walk>
		static void walk(Walk walk, MapTable& asset);
	};

	extern template class walked_asset<map_table, MapTable, ASSET_TYPE_MAPTABLE>;

	class game_type : public walked_asset<game_type, GameType, ASSET_TYPE_GAMETYPE>
	{
	public:
		static constexpr auto folder = "gametype";
		static constexpr auto extension = ".gametypeb";

		template <typename Walk>
		static void walk(Walk walk, GameType& asset);
	};

	extern template class walked_asset<game_type, GameType, ASSET_TYPE_GAMETYPE>;

	class game_type_table : public walked_asset<game_type_table, GameTypeTable, ASSET_TYPE_GAMETYPETABLE>
	{
	public:
		static constexpr auto folder = "gametypetable";
		static constexpr auto extension = ".gametypetableb";

		template <typename Walk>
		static void walk(Walk walk, GameTypeTable& asset);
	};

	extern template class walked_asset<game_type_table, GameTypeTable, ASSET_TYPE_GAMETYPETABLE>;

	class sound_speaker_map : public walked_asset<sound_speaker_map, SoundSpeakerMap, ASSET_TYPE_SOUNDSPEAKERMAP>
	{
	public:
		static constexpr auto folder = "soundspeakermap";
		static constexpr auto extension = ".soundspeakermapb";

		template <typename Walk>
		static void walk(Walk walk, SoundSpeakerMap& asset);
	};

	extern template class walked_asset<sound_speaker_map, SoundSpeakerMap, ASSET_TYPE_SOUNDSPEAKERMAP>;

	class ai_shoot_styles_list : public walked_asset<ai_shoot_styles_list, AIShootStylesList, ASSET_TYPE_AISHOOTSTYLESLIST>
	{
	public:
		static constexpr auto folder = "aishootstyleslist";
		static constexpr auto extension = ".aishootstyleslistb";

		template <typename Walk>
		static void walk(Walk walk, AIShootStylesList& asset);
	};

	extern template class walked_asset<ai_shoot_styles_list, AIShootStylesList, ASSET_TYPE_AISHOOTSTYLESLIST>;

	class operator_list : public walked_asset<operator_list, OperatorList, ASSET_TYPE_OPERATORLIST>
	{
	public:
		static constexpr auto folder = "operatorlist";
		static constexpr auto extension = ".operatorlistb";

		template <typename Walk>
		static void walk(Walk walk, OperatorList& asset);
	};

	extern template class walked_asset<operator_list, OperatorList, ASSET_TYPE_OPERATORLIST>;

	class conversation : public walked_asset<conversation, Conversation, ASSET_TYPE_CONVERSATION>
	{
	public:
		static constexpr auto folder = "conversation";
		static constexpr auto extension = ".conversationb";

		template <typename Walk>
		static void walk(Walk walk, Conversation& asset);
	};

	extern template class walked_asset<conversation, Conversation, ASSET_TYPE_CONVERSATION>;

	class dismemberment : public walked_asset<dismemberment, Dismemberment, ASSET_TYPE_DISMEMBERMENT>
	{
	public:
		static constexpr auto folder = "dismemberment";
		static constexpr auto extension = ".dismembermentb";

		template <typename Walk>
		static void walk(Walk walk, Dismemberment& asset);
	};

	extern template class walked_asset<dismemberment, Dismemberment, ASSET_TYPE_DISMEMBERMENT>;

	class operator_skin : public walked_asset<operator_skin, OperatorSkin, ASSET_TYPE_OPERATORSKIN>
	{
	public:
		static constexpr auto folder = "operatorskin";
		static constexpr auto extension = ".operatorskinb";

		template <typename Walk>
		static void walk(Walk walk, OperatorSkin& asset);
	};

	extern template class walked_asset<operator_skin, OperatorSkin, ASSET_TYPE_OPERATORSKIN>;

	class ai_obstacle : public walked_asset<ai_obstacle, AIObstacle, ASSET_TYPE_AIOBSTACLE>
	{
	public:
		static constexpr auto folder = "aiobstacle";
		static constexpr auto extension = ".aiobstacleb";

		template <typename Walk>
		static void walk(Walk walk, AIObstacle& asset);
	};

	extern template class walked_asset<ai_obstacle, AIObstacle, ASSET_TYPE_AIOBSTACLE>;

	class char_coll_bounds : public walked_asset<char_coll_bounds, CharCollBounds, ASSET_TYPE_CHARCOLLBOUNDS>
	{
	public:
		static constexpr auto folder = "charcollbounds";
		static constexpr auto extension = ".charcollboundsb";

		template <typename Walk>
		static void walk(Walk walk, CharCollBounds& asset);
	};

	extern template class walked_asset<char_coll_bounds, CharCollBounds, ASSET_TYPE_CHARCOLLBOUNDS>;

	class pbg_post_fx_bundle_nvt : public walked_asset<pbg_post_fx_bundle_nvt, PBGPostFxBundleNvt, ASSET_TYPE_PBGPOSTFXBUNDLENVT>
	{
	public:
		static constexpr auto folder = "pbgpostfxbundlenvt";
		static constexpr auto extension = ".pbgpostfxbundlenvtb";

		template <typename Walk>
		static void walk(Walk walk, PBGPostFxBundleNvt& asset);
	};

	extern template class walked_asset<pbg_post_fx_bundle_nvt, PBGPostFxBundleNvt, ASSET_TYPE_PBGPOSTFXBUNDLENVT>;

	class weather_tile : public walked_asset<weather_tile, WeatherTile, ASSET_TYPE_WEATHERTILE>
	{
	public:
		static constexpr auto folder = "weathertile";
		static constexpr auto extension = ".weathertileb";

		template <typename Walk>
		static void walk(Walk walk, WeatherTile& asset);
	};

	extern template class walked_asset<weather_tile, WeatherTile, ASSET_TYPE_WEATHERTILE>;

	class indoor_exclusion_tile : public walked_asset<indoor_exclusion_tile, IndoorExclusionTile, ASSET_TYPE_INDOOREXCLUSIONTILE>
	{
	public:
		static constexpr auto folder = "indoorexclusiontile";
		static constexpr auto extension = ".indoorexclusiontileb";

		template <typename Walk>
		static void walk(Walk walk, IndoorExclusionTile& asset);
	};

	extern template class walked_asset<indoor_exclusion_tile, IndoorExclusionTile, ASSET_TYPE_INDOOREXCLUSIONTILE>;

	class xanim_tree : public walked_asset<xanim_tree, XAnimTree, ASSET_TYPE_XANIMTREE>
	{
	public:
		static constexpr auto folder = "xanimtree";
		static constexpr auto extension = ".xanimtreeb";

		template <typename Walk>
		static void walk(Walk walk, XAnimTree& asset);
	};

	extern template class walked_asset<xanim_tree, XAnimTree, ASSET_TYPE_XANIMTREE>;

	class localize_asset_entry_dev : public walked_asset<localize_asset_entry_dev, LocalizeAssetEntryDev, ASSET_TYPE_LOCALIZEASSETENTRYDEV>
	{
	public:
		static constexpr auto folder = "localizeassetentrydev";
		static constexpr auto extension = ".localizeassetentrydevb";

		template <typename Walk>
		static void walk(Walk walk, LocalizeAssetEntryDev& asset);
	};

	extern template class walked_asset<localize_asset_entry_dev, LocalizeAssetEntryDev, ASSET_TYPE_LOCALIZEASSETENTRYDEV>;

	class xanim_set_parameters : public walked_asset<xanim_set_parameters, XAnimSetParameters, ASSET_TYPE_XANIMSETPARAMETERS>
	{
	public:
		static constexpr auto folder = "xanimsetparameters";
		static constexpr auto extension = ".xanimsetparametersb";

		template <typename Walk>
		static void walk(Walk walk, XAnimSetParameters& asset);
	};

	extern template class walked_asset<xanim_set_parameters, XAnimSetParameters, ASSET_TYPE_XANIMSETPARAMETERS>;

	class custom_damage_pattern : public walked_asset<custom_damage_pattern, CustomDamagePattern, ASSET_TYPE_CUSTOMDAMAGEPATTERN>
	{
	public:
		static constexpr auto folder = "customdamagepattern";
		static constexpr auto extension = ".customdamagepatternb";

		template <typename Walk>
		static void walk(Walk walk, CustomDamagePattern& asset);
	};

	extern template class walked_asset<custom_damage_pattern, CustomDamagePattern, ASSET_TYPE_CUSTOMDAMAGEPATTERN>;

	class weapon_tunables : public walked_asset<weapon_tunables, WeaponTunables, ASSET_TYPE_WEAPONTUNABLES>
	{
	public:
		static constexpr auto folder = "weapontunables";
		static constexpr auto extension = ".weapontunablesb";

		template <typename Walk>
		static void walk(Walk walk, WeaponTunables& asset);
	};

	extern template class walked_asset<weapon_tunables, WeaponTunables, ASSET_TYPE_WEAPONTUNABLES>;

	class reactive_audio_package : public walked_asset<reactive_audio_package, ReactiveAudioPackage, ASSET_TYPE_REACTIVEAUDIOPACKAGE>
	{
	public:
		static constexpr auto folder = "reactiveaudiopackage";
		static constexpr auto extension = ".reactiveaudiopackageb";

		template <typename Walk>
		static void walk(Walk walk, ReactiveAudioPackage& asset);
	};

	extern template class walked_asset<reactive_audio_package, ReactiveAudioPackage, ASSET_TYPE_REACTIVEAUDIOPACKAGE>;

	class ambient_sfx_package : public walked_asset<ambient_sfx_package, AmbientSfxPackage, ASSET_TYPE_AMBIENTSFXPACKAGE>
	{
	public:
		static constexpr auto folder = "ambientsfxpackage";
		static constexpr auto extension = ".ambientsfxpackageb";

		template <typename Walk>
		static void walk(Walk walk, AmbientSfxPackage& asset);
	};

	extern template class walked_asset<ambient_sfx_package, AmbientSfxPackage, ASSET_TYPE_AMBIENTSFXPACKAGE>;

	class object_store_project : public walked_asset<object_store_project, ObjectStoreProject, ASSET_TYPE_OBJECTSTOREPROJECT>
	{
	public:
		static constexpr auto folder = "objectstoreproject";
		static constexpr auto extension = ".objectstoreprojectb";

		template <typename Walk>
		static void walk(Walk walk, ObjectStoreProject& asset);
	};

	extern template class walked_asset<object_store_project, ObjectStoreProject, ASSET_TYPE_OBJECTSTOREPROJECT>;

	class object_store_game_mode : public walked_asset<object_store_game_mode, ObjectStoreGameMode, ASSET_TYPE_OBJECTSTOREGAMEMODE>
	{
	public:
		static constexpr auto folder = "objectstoregamemode";
		static constexpr auto extension = ".objectstoregamemodeb";

		template <typename Walk>
		static void walk(Walk walk, ObjectStoreGameMode& asset);
	};

	extern template class walked_asset<object_store_game_mode, ObjectStoreGameMode, ASSET_TYPE_OBJECTSTOREGAMEMODE>;

	class procedural_bone_lod_settings : public walked_asset<procedural_bone_lod_settings, ProceduralBoneLodSettings, ASSET_TYPE_PROCEDURALBONELODSETTINGS>
	{
	public:
		static constexpr auto folder = "proceduralbonelodsettings";
		static constexpr auto extension = ".proceduralbonelodsettingsb";

		template <typename Walk>
		static void walk(Walk walk, ProceduralBoneLodSettings& asset);
	};

	extern template class walked_asset<procedural_bone_lod_settings, ProceduralBoneLodSettings, ASSET_TYPE_PROCEDURALBONELODSETTINGS>;

	class snd_master_preset : public walked_asset<snd_master_preset, SndMasterPreset, ASSET_TYPE_SNDMASTERPRESET>
	{
	public:
		static constexpr auto folder = "sndmasterpreset";
		static constexpr auto extension = ".sndmasterpresetb";

		template <typename Walk>
		static void walk(Walk walk, SndMasterPreset& asset);
	};

	extern template class walked_asset<snd_master_preset, SndMasterPreset, ASSET_TYPE_SNDMASTERPRESET>;

	class material_flipbook_params : public walked_asset<material_flipbook_params, MaterialFlipbookParams, ASSET_TYPE_MATERIALFLIPBOOKPARAMS>
	{
	public:
		static constexpr auto folder = "materialflipbookparams";
		static constexpr auto extension = ".materialflipbookparamsb";

		template <typename Walk>
		static void walk(Walk walk, MaterialFlipbookParams& asset);
	};

	extern template class walked_asset<material_flipbook_params, MaterialFlipbookParams, ASSET_TYPE_MATERIALFLIPBOOKPARAMS>;

	class material_uv_distortion_params : public walked_asset<material_uv_distortion_params, MaterialUVDistortionParams, ASSET_TYPE_MATERIALUVDISTORTIONPARAMS>
	{
	public:
		static constexpr auto folder = "materialuvdistortionparams";
		static constexpr auto extension = ".materialuvdistortionparamsb";

		template <typename Walk>
		static void walk(Walk walk, MaterialUVDistortionParams& asset);
	};

	extern template class walked_asset<material_uv_distortion_params, MaterialUVDistortionParams, ASSET_TYPE_MATERIALUVDISTORTIONPARAMS>;

	class reactive_vfx_package : public walked_asset<reactive_vfx_package, ReactiveVfxPackage, ASSET_TYPE_REACTIVEVFXPACKAGE>
	{
	public:
		static constexpr auto folder = "reactivevfxpackage";
		static constexpr auto extension = ".reactivevfxpackageb";

		template <typename Walk>
		static void walk(Walk walk, ReactiveVfxPackage& asset);
	};

	extern template class walked_asset<reactive_vfx_package, ReactiveVfxPackage, ASSET_TYPE_REACTIVEVFXPACKAGE>;

	class attachment_blueprint : public walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>
	{
	public:
		static constexpr auto folder = "attachmentblueprint";
		static constexpr auto extension = ".attachmentblueprintb";

		template <typename Walk>
		static void walk(Walk walk, AttachmentBlueprint& asset);
	};

	extern template class walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>;

	class weapon_blueprint : public walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>
	{
	public:
		static constexpr auto folder = "weaponblueprint";
		static constexpr auto extension = ".weaponblueprintb";

		template <typename Walk>
		static void walk(Walk walk, WeaponBlueprint& asset);
	};

	extern template class walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>;

	class reactive_operator : public walked_asset<reactive_operator, ReactiveOperator, ASSET_TYPE_REACTIVEOPERATOR>
	{
	public:
		static constexpr auto folder = "reactiveoperator";
		static constexpr auto extension = ".reactiveoperatorb";

		template <typename Walk>
		static void walk(Walk walk, ReactiveOperator& asset);
	};

	extern template class walked_asset<reactive_operator, ReactiveOperator, ASSET_TYPE_REACTIVEOPERATOR>;

	class player_spawn_settings : public walked_asset<player_spawn_settings, PlayerSpawnSettings, ASSET_TYPE_PLAYERSPAWNSETTINGS>
	{
	public:
		static constexpr auto folder = "playerspawnsettings";
		static constexpr auto extension = ".playerspawnsettingsb";

		template <typename Walk>
		static void walk(Walk walk, PlayerSpawnSettings& asset);
	};

	extern template class walked_asset<player_spawn_settings, PlayerSpawnSettings, ASSET_TYPE_PLAYERSPAWNSETTINGS>;

	class water_buoyancy : public walked_asset<water_buoyancy, WaterBuoyancy, ASSET_TYPE_WATERBUOYANCY>
	{
	public:
		static constexpr auto folder = "waterbuoyancy";
		static constexpr auto extension = ".waterbuoyancyb";

		template <typename Walk>
		static void walk(Walk walk, WaterBuoyancy& asset);
	};

	extern template class walked_asset<water_buoyancy, WaterBuoyancy, ASSET_TYPE_WATERBUOYANCY>;

	class generic_blueprint : public walked_asset<generic_blueprint, GenericBlueprint, ASSET_TYPE_GENERICBLUEPRINT>
	{
	public:
		static constexpr auto folder = "genericblueprint";
		static constexpr auto extension = ".genericblueprintb";

		template <typename Walk>
		static void walk(Walk walk, GenericBlueprint& asset);
	};

	extern template class walked_asset<generic_blueprint, GenericBlueprint, ASSET_TYPE_GENERICBLUEPRINT>;

	class download_group_set : public walked_asset<download_group_set, DownloadGroupSet, ASSET_TYPE_DOWNLOADGROUPSET>
	{
	public:
		static constexpr auto folder = "downloadgroupset";
		static constexpr auto extension = ".downloadgroupsetb";

		template <typename Walk>
		static void walk(Walk walk, DownloadGroupSet& asset);
	};

	extern template class walked_asset<download_group_set, DownloadGroupSet, ASSET_TYPE_DOWNLOADGROUPSET>;

	class objective : public walked_asset<objective, Objective, ASSET_TYPE_OBJECTIVE>
	{
	public:
		static constexpr auto folder = "objective";
		static constexpr auto extension = ".objectiveb";

		template <typename Walk>
		static void walk(Walk walk, Objective& asset);
	};

	extern template class walked_asset<objective, Objective, ASSET_TYPE_OBJECTIVE>;

	class compass_data : public walked_asset<compass_data, CompassData, ASSET_TYPE_COMPASSDATA>
	{
	public:
		static constexpr auto folder = "compassdata";
		static constexpr auto extension = ".compassdatab";

		template <typename Walk>
		static void walk(Walk walk, CompassData& asset);
	};

	extern template class walked_asset<compass_data, CompassData, ASSET_TYPE_COMPASSDATA>;

	class physics_debug_data : public walked_asset<physics_debug_data, PhysicsDebugData, ASSET_TYPE_PHYSICS_DEBUG_DATA>
	{
	public:
		static constexpr auto folder = "physicsdebugdata";
		static constexpr auto extension = ".physicsdebugdatab";

		template <typename Walk>
		static void walk(Walk walk, PhysicsDebugData& asset);
	};

	extern template class walked_asset<physics_debug_data, PhysicsDebugData, ASSET_TYPE_PHYSICS_DEBUG_DATA>;

	class pbgbloom : public walked_asset<pbgbloom, Pbgbloom, ASSET_TYPE_PBGBLOOM>
	{
	public:
		static constexpr auto folder = "pbgbloom";
		static constexpr auto extension = ".pbgbloomb";

		template <typename Walk>
		static void walk(Walk walk, Pbgbloom& asset);
	};

	extern template class walked_asset<pbgbloom, Pbgbloom, ASSET_TYPE_PBGBLOOM>;

	class pbgcolor : public walked_asset<pbgcolor, PBGColor, ASSET_TYPE_PBGCOLOR>
	{
	public:
		static constexpr auto folder = "pbgcolor";
		static constexpr auto extension = ".pbgcolorb";

		template <typename Walk>
		static void walk(Walk walk, PBGColor& asset);
	};

	extern template class walked_asset<pbgcolor, PBGColor, ASSET_TYPE_PBGCOLOR>;

	class pbgeffects : public walked_asset<pbgeffects, PbgEffects, ASSET_TYPE_PBGEFFECTS>
	{
	public:
		static constexpr auto folder = "pbgeffects";
		static constexpr auto extension = ".pbgeffectsb";

		template <typename Walk>
		static void walk(Walk walk, PbgEffects& asset);
	};

	extern template class walked_asset<pbgeffects, PbgEffects, ASSET_TYPE_PBGEFFECTS>;

	class atmosphericfog : public walked_asset<atmosphericfog, Atmosphericfog, ASSET_TYPE_ATMOSPHERICFOG>
	{
	public:
		static constexpr auto folder = "atmosphericfog";
		static constexpr auto extension = ".atmosphericfogb";

		template <typename Walk>
		static void walk(Walk walk, Atmosphericfog& asset);
	};

	extern template class walked_asset<atmosphericfog, Atmosphericfog, ASSET_TYPE_ATMOSPHERICFOG>;

	class volumetricfog : public walked_asset<volumetricfog, Volumetricfog, ASSET_TYPE_VOLUMETRICFOG>
	{
	public:
		static constexpr auto folder = "volumetricfog";
		static constexpr auto extension = ".volumetricfogb";

		template <typename Walk>
		static void walk(Walk walk, Volumetricfog& asset);
	};

	extern template class walked_asset<volumetricfog, Volumetricfog, ASSET_TYPE_VOLUMETRICFOG>;

	class gscgdb : public walked_asset<gscgdb, Gscgdb, ASSET_TYPE_GSCGDB>
	{
	public:
		static constexpr auto folder = "gscgdb";
		static constexpr auto extension = ".gscgdbb";

		template <typename Walk>
		static void walk(Walk walk, Gscgdb& asset);
	};

	extern template class walked_asset<gscgdb, Gscgdb, ASSET_TYPE_GSCGDB>;

	class materialstandard : public walked_asset<materialstandard, MaterialStandard, ASSET_TYPE_MATERIALSTANDARD>
	{
	public:
		static constexpr auto folder = "materialstandard";
		static constexpr auto extension = ".materialstandardb";

		template <typename Walk>
		static void walk(Walk walk, MaterialStandard& asset);
	};

	extern template class walked_asset<materialstandard, MaterialStandard, ASSET_TYPE_MATERIALSTANDARD>;

	class battlechattertree : public walked_asset<battlechattertree, Battlechattertree, ASSET_TYPE_BATTLECHATTERTREE>
	{
	public:
		static constexpr auto folder = "battlechattertree";
		static constexpr auto extension = ".battlechattertreeb";

		template <typename Walk>
		static void walk(Walk walk, Battlechattertree& asset);
	};

	extern template class walked_asset<battlechattertree, Battlechattertree, ASSET_TYPE_BATTLECHATTERTREE>;

	class battlechatterevent : public walked_asset<battlechatterevent, Battlechatterevent, ASSET_TYPE_BATTLECHATTEREVENT>
	{
	public:
		static constexpr auto folder = "battlechatterevent";
		static constexpr auto extension = ".battlechattereventb";

		template <typename Walk>
		static void walk(Walk walk, Battlechatterevent& asset);
	};

	extern template class walked_asset<battlechatterevent, Battlechatterevent, ASSET_TYPE_BATTLECHATTEREVENT>;

	class xboneset : public walked_asset<xboneset, XBoneSet, ASSET_TYPE_XBONESET>
	{
	public:
		static constexpr auto folder = "xboneset";
		static constexpr auto extension = ".xbonesetb";

		template <typename Walk>
		static void walk(Walk walk, XBoneSet& asset);
	};

	extern template class walked_asset<xboneset, XBoneSet, ASSET_TYPE_XBONESET>;

	class radianttelemetry : public walked_asset<radianttelemetry, RadiantTelemetry, ASSET_TYPE_RADIANTTELEMETRY>
	{
	public:
		static constexpr auto folder = "radianttelemetry";
		static constexpr auto extension = ".radianttelemetryb";

		template <typename Walk>
		static void walk(Walk walk, RadiantTelemetry& asset);
	};

	extern template class walked_asset<radianttelemetry, RadiantTelemetry, ASSET_TYPE_RADIANTTELEMETRY>;

	class timelapsesky : public walked_asset<timelapsesky, Timelapsesky, ASSET_TYPE_TIMELAPSESKY>
	{
	public:
		static constexpr auto folder = "timelapsesky";
		static constexpr auto extension = ".timelapseskyb";

		template <typename Walk>
		static void walk(Walk walk, Timelapsesky& asset);
	};

	extern template class walked_asset<timelapsesky, Timelapsesky, ASSET_TYPE_TIMELAPSESKY>;

	class materialdebugdata : public walked_asset<materialdebugdata, Materialdebugdata, ASSET_TYPE_MATERIALDEBUGDATA>
	{
	public:
		static constexpr auto folder = "materialdebugdata";
		static constexpr auto extension = ".materialdebugdatab";

		template <typename Walk>
		static void walk(Walk walk, Materialdebugdata& asset);
	};

	extern template class walked_asset<materialdebugdata, Materialdebugdata, ASSET_TYPE_MATERIALDEBUGDATA>;

	class reactivestageset : public walked_asset<reactivestageset, ReactiveStageSet, ASSET_TYPE_REACTIVESTAGESET>
	{
	public:
		static constexpr auto folder = "reactivestageset";
		static constexpr auto extension = ".reactivestagesetb";

		template <typename Walk>
		static void walk(Walk walk, ReactiveStageSet& asset);
	};

	extern template class walked_asset<reactivestageset, ReactiveStageSet, ASSET_TYPE_REACTIVESTAGESET>;

	class operator_asset : public walked_asset<operator_asset, Operator, ASSET_TYPE_OPERATOR>
	{
	public:
		static constexpr auto folder = "operatorasset";
		static constexpr auto extension = ".operatorassetb";

		template <typename Walk>
		static void walk(Walk walk, Operator& asset);
	};

	extern template class walked_asset<operator_asset, Operator, ASSET_TYPE_OPERATOR>;

	class socialplayerprofile : public walked_asset<socialplayerprofile, Socialplayerprofile, ASSET_TYPE_SOCIALPLAYERPROFILE>
	{
	public:
		static constexpr auto folder = "socialplayerprofile";
		static constexpr auto extension = ".socialplayerprofileb";

		template <typename Walk>
		static void walk(Walk walk, Socialplayerprofile& asset);
	};

	extern template class walked_asset<socialplayerprofile, Socialplayerprofile, ASSET_TYPE_SOCIALPLAYERPROFILE>;

	class xanimparammodifier : public walked_asset<xanimparammodifier, Xanimparammodifier, ASSET_TYPE_XANIMPARAMMODIFIER>
	{
	public:
		static constexpr auto folder = "xanimparammodifier";
		static constexpr auto extension = ".xanimparammodifierb";

		template <typename Walk>
		static void walk(Walk walk, Xanimparammodifier& asset);
	};

	extern template class walked_asset<xanimparammodifier, Xanimparammodifier, ASSET_TYPE_XANIMPARAMMODIFIER>;

	class emote : public walked_asset<emote, Emote, ASSET_TYPE_EMOTE>
	{
	public:
		static constexpr auto folder = "emote";
		static constexpr auto extension = ".emoteb";

		template <typename Walk>
		static void walk(Walk walk, Emote& asset);
	};

	extern template class walked_asset<emote, Emote, ASSET_TYPE_EMOTE>;

	class emotetransient : public walked_asset<emotetransient, Emotetransient, ASSET_TYPE_EMOTETRANSIENT>
	{
	public:
		static constexpr auto folder = "emotetransient";
		static constexpr auto extension = ".emotetransientb";

		template <typename Walk>
		static void walk(Walk walk, Emotetransient& asset);
	};

	extern template class walked_asset<emotetransient, Emotetransient, ASSET_TYPE_EMOTETRANSIENT>;

	class worldmodelattachment : public walked_asset<worldmodelattachment, WorldModelAttachment, ASSET_TYPE_WORLDMODELATTACHMENT>
	{
	public:
		static constexpr auto folder = "worldmodelattachment";
		static constexpr auto extension = ".worldmodelattachmentb";

		template <typename Walk>
		static void walk(Walk walk, WorldModelAttachment& asset);
	};

	extern template class walked_asset<worldmodelattachment, WorldModelAttachment, ASSET_TYPE_WORLDMODELATTACHMENT>;

	class sndweaponreflectiondeltatweaks : public walked_asset<sndweaponreflectiondeltatweaks, SndWeaponReflectionDeltaTweaks, ASSET_TYPE_SNDWEAPONREFLECTIONDELTATWEAKS>
	{
	public:
		static constexpr auto folder = "sndweaponreflectiondeltatweaks";
		static constexpr auto extension = ".sndweaponreflectiondeltatweaksb";

		template <typename Walk>
		static void walk(Walk walk, SndWeaponReflectionDeltaTweaks& asset);
	};

	extern template class walked_asset<sndweaponreflectiondeltatweaks, SndWeaponReflectionDeltaTweaks, ASSET_TYPE_SNDWEAPONREFLECTIONDELTATWEAKS>;

	class spray : public walked_asset<spray, Spray, ASSET_TYPE_SPRAY>
	{
	public:
		static constexpr auto folder = "spray";
		static constexpr auto extension = ".sprayb";

		template <typename Walk>
		static void walk(Walk walk, Spray& asset);
	};

	extern template class walked_asset<spray, Spray, ASSET_TYPE_SPRAY>;

	class aibcsoundaliastable : public walked_asset<aibcsoundaliastable, Aibcsoundaliastable, ASSET_TYPE_AIBCSOUNDALIASTABLE>
	{
	public:
		static constexpr auto folder = "aibcsoundaliastable";
		static constexpr auto extension = ".aibcsoundaliastableb";

		template <typename Walk>
		static void walk(Walk walk, Aibcsoundaliastable& asset);
	};

	extern template class walked_asset<aibcsoundaliastable, Aibcsoundaliastable, ASSET_TYPE_AIBCSOUNDALIASTABLE>;

	class airoutine : public walked_asset<airoutine, Airoutine, ASSET_TYPE_AIROUTINE>
	{
	public:
		static constexpr auto folder = "airoutine";
		static constexpr auto extension = ".airoutineb";

		template <typename Walk>
		static void walk(Walk walk, Airoutine& asset);
	};

	extern template class walked_asset<airoutine, Airoutine, ASSET_TYPE_AIROUTINE>;

	class shockwave : public walked_asset<shockwave, Shockwave, ASSET_TYPE_SHOCKWAVE>
	{
	public:
		static constexpr auto folder = "shockwave";
		static constexpr auto extension = ".shockwaveb";

		template <typename Walk>
		static void walk(Walk walk, Shockwave& asset);
	};

	extern template class walked_asset<shockwave, Shockwave, ASSET_TYPE_SHOCKWAVE>;

	class playerlookatprofile : public walked_asset<playerlookatprofile, Playerlookatprofile, ASSET_TYPE_PLAYERLOOKATPROFILE>
	{
	public:
		static constexpr auto folder = "playerlookatprofile";
		static constexpr auto extension = ".playerlookatprofileb";

		template <typename Walk>
		static void walk(Walk walk, Playerlookatprofile& asset);
	};

	extern template class walked_asset<playerlookatprofile, Playerlookatprofile, ASSET_TYPE_PLAYERLOOKATPROFILE>;

	class ai_token_collections : public walked_asset<ai_token_collections, AiTokenCollections, ASSET_TYPE_AI_TOKEN_COLLECTIONS>
	{
	public:
		static constexpr auto folder = "aitokencollections";
		static constexpr auto extension = ".aitokencollectionsb";

		template <typename Walk>
		static void walk(Walk walk, AiTokenCollections& asset);
	};

	extern template class walked_asset<ai_token_collections, AiTokenCollections, ASSET_TYPE_AI_TOKEN_COLLECTIONS>;

	class ai_token_definitions : public walked_asset<ai_token_definitions, AiTokenDefinitions, ASSET_TYPE_AI_TOKEN_DEFINITIONS>
	{
	public:
		static constexpr auto folder = "aitokendefinitions";
		static constexpr auto extension = ".aitokendefinitionsb";

		template <typename Walk>
		static void walk(Walk walk, AiTokenDefinitions& asset);
	};

	extern template class walked_asset<ai_token_definitions, AiTokenDefinitions, ASSET_TYPE_AI_TOKEN_DEFINITIONS>;

	class ai_token_stealing_definitions : public walked_asset<ai_token_stealing_definitions, AiTokenStealingDefinitions, ASSET_TYPE_AI_TOKEN_STEALING_DEFINITIONS>
	{
	public:
		static constexpr auto folder = "aitokenstealingdefinitions";
		static constexpr auto extension = ".aitokenstealingdefinitionsb";

		template <typename Walk>
		static void walk(Walk walk, AiTokenStealingDefinitions& asset);
	};

	extern template class walked_asset<ai_token_stealing_definitions, AiTokenStealingDefinitions, ASSET_TYPE_AI_TOKEN_STEALING_DEFINITIONS>;

	class ai_token_types : public walked_asset<ai_token_types, AiTokenTypes, ASSET_TYPE_AI_TOKEN_TYPES>
	{
	public:
		static constexpr auto folder = "aitokentypes";
		static constexpr auto extension = ".aitokentypesb";

		template <typename Walk>
		static void walk(Walk walk, AiTokenTypes& asset);
	};

	extern template class walked_asset<ai_token_types, AiTokenTypes, ASSET_TYPE_AI_TOKEN_TYPES>;

	class posematchingasmconfig : public walked_asset<posematchingasmconfig, PoseMatchingAsmConfig, ASSET_TYPE_POSEMATCHINGASMCONFIG>
	{
	public:
		static constexpr auto folder = "posematchingasmconfig";
		static constexpr auto extension = ".posematchingasmconfigb";

		template <typename Walk>
		static void walk(Walk walk, PoseMatchingAsmConfig& asset);
	};

	extern template class walked_asset<posematchingasmconfig, PoseMatchingAsmConfig, ASSET_TYPE_POSEMATCHINGASMCONFIG>;

	class deployableweaponconfig : public walked_asset<deployableweaponconfig, DeployableWeaponConfig, ASSET_TYPE_DEPLOYABLEWEAPONCONFIG>
	{
	public:
		static constexpr auto folder = "deployableweaponconfig";
		static constexpr auto extension = ".deployableweaponconfigb";

		template <typename Walk>
		static void walk(Walk walk, DeployableWeaponConfig& asset);
	};

	extern template class walked_asset<deployableweaponconfig, DeployableWeaponConfig, ASSET_TYPE_DEPLOYABLEWEAPONCONFIG>;

	class parachutedata : public walked_asset<parachutedata, Parachutedata, ASSET_TYPE_PARACHUTEDATA>
	{
	public:
		static constexpr auto folder = "parachutedata";
		static constexpr auto extension = ".parachutedatab";

		template <typename Walk>
		static void walk(Walk walk, Parachutedata& asset);
	};

	extern template class walked_asset<parachutedata, Parachutedata, ASSET_TYPE_PARACHUTEDATA>;

	class weatherimpactsfxtable : public walked_asset<weatherimpactsfxtable, WeatherImpactSfxTable, ASSET_TYPE_WEATHERIMPACTSFXTABLE>
	{
	public:
		static constexpr auto folder = "weatherimpactsfxtable";
		static constexpr auto extension = ".weatherimpactsfxtableb";

		template <typename Walk>
		static void walk(Walk walk, WeatherImpactSfxTable& asset);
	};

	extern template class walked_asset<weatherimpactsfxtable, WeatherImpactSfxTable, ASSET_TYPE_WEATHERIMPACTSFXTABLE>;

	class indexedlisttype : public walked_asset<indexedlisttype, Indexedlisttype, ASSET_TYPE_INDEXEDLISTTYPE>
	{
	public:
		static constexpr auto folder = "indexedlisttype";
		static constexpr auto extension = ".indexedlisttypeb";

		template <typename Walk>
		static void walk(Walk walk, Indexedlisttype& asset);
	};

	extern template class walked_asset<indexedlisttype, Indexedlisttype, ASSET_TYPE_INDEXEDLISTTYPE>;

	class volumetricsmokesettings : public walked_asset<volumetricsmokesettings, VolumetricSmokeSettings, ASSET_TYPE_VOLUMETRICSMOKESETTINGS>
	{
	public:
		static constexpr auto folder = "volumetricsmokesettings";
		static constexpr auto extension = ".volumetricsmokesettingsb";

		template <typename Walk>
		static void walk(Walk walk, VolumetricSmokeSettings& asset);
	};

	extern template class walked_asset<volumetricsmokesettings, VolumetricSmokeSettings, ASSET_TYPE_VOLUMETRICSMOKESETTINGS>;

	class timeline : public walked_asset<timeline, Timeline, ASSET_TYPE_TIMELINE>
	{
	public:
		static constexpr auto folder = "timeline";
		static constexpr auto extension = ".timelineb";

		template <typename Walk>
		static void walk(Walk walk, Timeline& asset);
	};

	extern template class walked_asset<timeline, Timeline, ASSET_TYPE_TIMELINE>;

	class radar : public walked_asset<radar, Radar, ASSET_TYPE_RADAR>
	{
	public:
		static constexpr auto folder = "radar";
		static constexpr auto extension = ".radarb";

		template <typename Walk>
		static void walk(Walk walk, Radar& asset);
	};

	extern template class walked_asset<radar, Radar, ASSET_TYPE_RADAR>;

	class contraildata : public walked_asset<contraildata, Contraildata, ASSET_TYPE_CONTRAILDATA>
	{
	public:
		static constexpr auto folder = "contraildata";
		static constexpr auto extension = ".contraildatab";

		template <typename Walk>
		static void walk(Walk walk, Contraildata& asset);
	};

	extern template class walked_asset<contraildata, Contraildata, ASSET_TYPE_CONTRAILDATA>;

	class vehleanoutanimcurveset : public walked_asset<vehleanoutanimcurveset, VehLeanOutAnimCurveSet, ASSET_TYPE_VEHLEANOUTANIMCURVESET>
	{
	public:
		static constexpr auto folder = "vehleanoutanimcurveset";
		static constexpr auto extension = ".vehleanoutanimcurvesetb";

		template <typename Walk>
		static void walk(Walk walk, VehLeanOutAnimCurveSet& asset);
	};

	extern template class walked_asset<vehleanoutanimcurveset, VehLeanOutAnimCurveSet, ASSET_TYPE_VEHLEANOUTANIMCURVESET>;

	class objectstoretitleidgroup : public walked_asset<objectstoretitleidgroup, Objectstoretitleidgroup, ASSET_TYPE_OBJECTSTORETITLEIDGROUP>
	{
	public:
		static constexpr auto folder = "objectstoretitleidgroup";
		static constexpr auto extension = ".objectstoretitleidgroupb";

		template <typename Walk>
		static void walk(Walk walk, Objectstoretitleidgroup& asset);
	};

	extern template class walked_asset<objectstoretitleidgroup, Objectstoretitleidgroup, ASSET_TYPE_OBJECTSTORETITLEIDGROUP>;

	class sndzoneweather : public walked_asset<sndzoneweather, SndZoneWeather, ASSET_TYPE_SNDZONEWEATHER>
	{
	public:
		static constexpr auto folder = "sndzoneweather";
		static constexpr auto extension = ".sndzoneweatherb";

		template <typename Walk>
		static void walk(Walk walk, SndZoneWeather& asset);
	};

	extern template class walked_asset<sndzoneweather, SndZoneWeather, ASSET_TYPE_SNDZONEWEATHER>;

	class weatherprecipitationsfxpackage : public walked_asset<weatherprecipitationsfxpackage, WeatherPrecipitationSfxPackage, ASSET_TYPE_WEATHERPRECIPITATIONSFXPACKAGE>
	{
	public:
		static constexpr auto folder = "weatherprecipitationsfxpackage";
		static constexpr auto extension = ".weatherprecipitationsfxpackageb";

		template <typename Walk>
		static void walk(Walk walk, WeatherPrecipitationSfxPackage& asset);
	};

	extern template class walked_asset<weatherprecipitationsfxpackage, WeatherPrecipitationSfxPackage, ASSET_TYPE_WEATHERPRECIPITATIONSFXPACKAGE>;

	class footstepsurfacetable : public walked_asset<footstepsurfacetable, FootstepSurfaceTable, ASSET_TYPE_FOOTSTEPSURFACETABLE>
	{
	public:
		static constexpr auto folder = "footstepsurfacetable";
		static constexpr auto extension = ".footstepsurfacetableb";

		template <typename Walk>
		static void walk(Walk walk, FootstepSurfaceTable& asset);
	};

	extern template class walked_asset<footstepsurfacetable, FootstepSurfaceTable, ASSET_TYPE_FOOTSTEPSURFACETABLE>;

	class weatherdistantsfxpackage : public walked_asset<weatherdistantsfxpackage, WeatherDistantSfxPackage, ASSET_TYPE_WEATHERDISTANTSFXPACKAGE>
	{
	public:
		static constexpr auto folder = "weatherdistantsfxpackage";
		static constexpr auto extension = ".weatherdistantsfxpackageb";

		template <typename Walk>
		static void walk(Walk walk, WeatherDistantSfxPackage& asset);
	};

	extern template class walked_asset<weatherdistantsfxpackage, WeatherDistantSfxPackage, ASSET_TYPE_WEATHERDISTANTSFXPACKAGE>;

	class hyperpose : public walked_asset<hyperpose, Hyperpose, ASSET_TYPE_HYPERPOSE>
	{
	public:
		static constexpr auto folder = "hyperpose";
		static constexpr auto extension = ".hyperposeb";

		template <typename Walk>
		static void walk(Walk walk, Hyperpose& asset);
	};

	extern template class walked_asset<hyperpose, Hyperpose, ASSET_TYPE_HYPERPOSE>;

	class iktarget : public walked_asset<iktarget, Iktarget, ASSET_TYPE_IKTARGET>
	{
	public:
		static constexpr auto folder = "iktarget";
		static constexpr auto extension = ".iktargetb";

		template <typename Walk>
		static void walk(Walk walk, Iktarget& asset);
	};

	extern template class walked_asset<iktarget, Iktarget, ASSET_TYPE_IKTARGET>;

	class physicsbodyqualitylibrary : public walked_asset<physicsbodyqualitylibrary, Physicsbodyqualitylibrary, ASSET_TYPE_PHYSICSBODYQUALITYLIBRARY>
	{
	public:
		static constexpr auto folder = "physicsbodyqualitylibrary";
		static constexpr auto extension = ".physicsbodyqualitylibraryb";

		template <typename Walk>
		static void walk(Walk walk, Physicsbodyqualitylibrary& asset);
	};

	extern template class walked_asset<physicsbodyqualitylibrary, Physicsbodyqualitylibrary, ASSET_TYPE_PHYSICSBODYQUALITYLIBRARY>;

	class physicsmotionpropertieslibrary : public walked_asset<physicsmotionpropertieslibrary, Physicsmotionpropertieslibrary, ASSET_TYPE_PHYSICSMOTIONPROPERTIESLIBRARY>
	{
	public:
		static constexpr auto folder = "physicsmotionpropertieslibrary";
		static constexpr auto extension = ".physicsmotionpropertieslibraryb";

		template <typename Walk>
		static void walk(Walk walk, Physicsmotionpropertieslibrary& asset);
	};

	extern template class walked_asset<physicsmotionpropertieslibrary, Physicsmotionpropertieslibrary, ASSET_TYPE_PHYSICSMOTIONPROPERTIESLIBRARY>;

	class impulsemotion : public walked_asset<impulsemotion, ImpulseMotion, ASSET_TYPE_IMPULSEMOTION>
	{
	public:
		static constexpr auto folder = "impulsemotion";
		static constexpr auto extension = ".impulsemotionb";

		template <typename Walk>
		static void walk(Walk walk, ImpulseMotion& asset);
	};

	extern template class walked_asset<impulsemotion, ImpulseMotion, ASSET_TYPE_IMPULSEMOTION>;

	class bestplaycam : public walked_asset<bestplaycam, Bestplaycam, ASSET_TYPE_BESTPLAYCAM>
	{
	public:
		static constexpr auto folder = "bestplaycam";
		static constexpr auto extension = ".bestplaycamb";

		template <typename Walk>
		static void walk(Walk walk, Bestplaycam& asset);
	};

	extern template class walked_asset<bestplaycam, Bestplaycam, ASSET_TYPE_BESTPLAYCAM>;

	class aidebugdata : public walked_asset<aidebugdata, Aidebugdata, ASSET_TYPE_AIDEBUGDATA>
	{
	public:
		static constexpr auto folder = "aidebugdata";
		static constexpr auto extension = ".aidebugdatab";

		template <typename Walk>
		static void walk(Walk walk, Aidebugdata& asset);
	};

	extern template class walked_asset<aidebugdata, Aidebugdata, ASSET_TYPE_AIDEBUGDATA>;

	class soundbankpackage : public walked_asset<soundbankpackage, SoundBankPackage, ASSET_TYPE_SOUNDBANKPACKAGE>
	{
	public:
		static constexpr auto folder = "soundbankpackage";
		static constexpr auto extension = ".soundbankpackageb";

		template <typename Walk>
		static void walk(Walk walk, SoundBankPackage& asset);
	};

	extern template class walked_asset<soundbankpackage, SoundBankPackage, ASSET_TYPE_SOUNDBANKPACKAGE>;

	class perlinnoise : public walked_asset<perlinnoise, Perlinnoise, ASSET_TYPE_PERLINNOISE>
	{
	public:
		static constexpr auto folder = "perlinnoise";
		static constexpr auto extension = ".perlinnoiseb";

		template <typename Walk>
		static void walk(Walk walk, Perlinnoise& asset);
	};

	extern template class walked_asset<perlinnoise, Perlinnoise, ASSET_TYPE_PERLINNOISE>;

	class dismembermenttype : public walked_asset<dismembermenttype, DismembermentType, ASSET_TYPE_DISMEMBERMENTTYPE>
	{
	public:
		static constexpr auto folder = "dismembermenttype";
		static constexpr auto extension = ".dismembermenttypeb";

		template <typename Walk>
		static void walk(Walk walk, DismembermentType& asset);
	};

	extern template class walked_asset<dismembermenttype, DismembermentType, ASSET_TYPE_DISMEMBERMENTTYPE>;

	class deatheffect : public walked_asset<deatheffect, DeathEffect, ASSET_TYPE_DEATHEFFECT>
	{
	public:
		static constexpr auto folder = "deatheffect";
		static constexpr auto extension = ".deatheffectb";

		template <typename Walk>
		static void walk(Walk walk, DeathEffect& asset);
	};

	extern template class walked_asset<deatheffect, DeathEffect, ASSET_TYPE_DEATHEFFECT>;

	class weaponsndreflectionzone : public walked_asset<weaponsndreflectionzone, WeaponSndReflectionZone, ASSET_TYPE_WEAPONSNDREFLECTIONZONE>
	{
	public:
		static constexpr auto folder = "weaponsndreflectionzone";
		static constexpr auto extension = ".weaponsndreflectionzoneb";

		template <typename Walk>
		static void walk(Walk walk, WeaponSndReflectionZone& asset);
	};

	extern template class walked_asset<weaponsndreflectionzone, WeaponSndReflectionZone, ASSET_TYPE_WEAPONSNDREFLECTIONZONE>;

	class weaponsndreflections : public walked_asset<weaponsndreflections, Weaponsndreflections, ASSET_TYPE_WEAPONSNDREFLECTIONS>
	{
	public:
		static constexpr auto folder = "weaponsndreflections";
		static constexpr auto extension = ".weaponsndreflectionsb";

		template <typename Walk>
		static void walk(Walk walk, Weaponsndreflections& asset);
	};

	extern template class walked_asset<weaponsndreflections, Weaponsndreflections, ASSET_TYPE_WEAPONSNDREFLECTIONS>;

	class objectstoreddlconfig : public walked_asset<objectstoreddlconfig, ObjectStoreDDLConfig, ASSET_TYPE_OBJECTSTOREDDLCONFIG>
	{
	public:
		static constexpr auto folder = "objectstoreddlconfig";
		static constexpr auto extension = ".objectstoreddlconfigb";

		template <typename Walk>
		static void walk(Walk walk, ObjectStoreDDLConfig& asset);
	};

	extern template class walked_asset<objectstoreddlconfig, ObjectStoreDDLConfig, ASSET_TYPE_OBJECTSTOREDDLCONFIG>;

	class objectstoreddlconfiggroup : public walked_asset<objectstoreddlconfiggroup, Objectstoreddlconfiggroup, ASSET_TYPE_OBJECTSTOREDDLCONFIGGROUP>
	{
	public:
		static constexpr auto folder = "objectstoreddlconfiggroup";
		static constexpr auto extension = ".objectstoreddlconfiggroupb";

		template <typename Walk>
		static void walk(Walk walk, Objectstoreddlconfiggroup& asset);
	};

	extern template class walked_asset<objectstoreddlconfiggroup, Objectstoreddlconfiggroup, ASSET_TYPE_OBJECTSTOREDDLCONFIGGROUP>;

	class grappleweapontunables : public walked_asset<grappleweapontunables, GrappleWeaponTunables, ASSET_TYPE_GRAPPLEWEAPONTUNABLES>
	{
	public:
		static constexpr auto folder = "grappleweapontunables";
		static constexpr auto extension = ".grappleweapontunablesb";

		template <typename Walk>
		static void walk(Walk walk, GrappleWeaponTunables& asset);
	};

	extern template class walked_asset<grappleweapontunables, GrappleWeaponTunables, ASSET_TYPE_GRAPPLEWEAPONTUNABLES>;

	class codcasterteamcustomization : public walked_asset<codcasterteamcustomization, CodcasterTeamCustomization, ASSET_TYPE_CODCASTERTEAMCUSTOMIZATION>
	{
	public:
		static constexpr auto folder = "codcasterteamcustomization";
		static constexpr auto extension = ".codcasterteamcustomizationb";

		template <typename Walk>
		static void walk(Walk walk, CodcasterTeamCustomization& asset);
	};

	extern template class walked_asset<codcasterteamcustomization, CodcasterTeamCustomization, ASSET_TYPE_CODCASTERTEAMCUSTOMIZATION>;

	class hyperposeasmasset : public walked_asset<hyperposeasmasset, HyperPoseAsmAsset, ASSET_TYPE_HYPERPOSEASMASSET>
	{
	public:
		static constexpr auto folder = "hyperposeasmasset";
		static constexpr auto extension = ".hyperposeasmassetb";

		template <typename Walk>
		static void walk(Walk walk, HyperPoseAsmAsset& asset);
	};

	extern template class walked_asset<hyperposeasmasset, HyperPoseAsmAsset, ASSET_TYPE_HYPERPOSEASMASSET>;

	class bulletpenetrationset : public walked_asset<bulletpenetrationset, BulletPenetrationSet, ASSET_TYPE_BULLETPENETRATIONSET>
	{
	public:
		static constexpr auto folder = "bulletpenetrationset";
		static constexpr auto extension = ".bulletpenetrationsetb";

		template <typename Walk>
		static void walk(Walk walk, BulletPenetrationSet& asset);
	};

	extern template class walked_asset<bulletpenetrationset, BulletPenetrationSet, ASSET_TYPE_BULLETPENETRATIONSET>;

	class lensflare : public walked_asset<lensflare, LensFlare, ASSET_TYPE_LENSFLARE>
	{
	public:
		static constexpr auto folder = "lensflare";
		static constexpr auto extension = ".lensflareb";

		template <typename Walk>
		static void walk(Walk walk, LensFlare& asset);
	};

	extern template class walked_asset<lensflare, LensFlare, ASSET_TYPE_LENSFLARE>;

	class assetstreamcollection : public walked_asset<assetstreamcollection, Assetstreamcollection, ASSET_TYPE_ASSETSTREAMCOLLECTION>
	{
	public:
		static constexpr auto folder = "assetstreamcollection";
		static constexpr auto extension = ".assetstreamcollectionb";

		template <typename Walk>
		static void walk(Walk walk, Assetstreamcollection& asset);
	};

	extern template class walked_asset<assetstreamcollection, Assetstreamcollection, ASSET_TYPE_ASSETSTREAMCOLLECTION>;

	class sndvolmod : public walked_asset<sndvolmod, Sndvolmod, ASSET_TYPE_SNDVOLMOD>
	{
	public:
		static constexpr auto folder = "sndvolmod";
		static constexpr auto extension = ".sndvolmodb";

		template <typename Walk>
		static void walk(Walk walk, Sndvolmod& asset);
	};

	extern template class walked_asset<sndvolmod, Sndvolmod, ASSET_TYPE_SNDVOLMOD>;

	class omnvar : public walked_asset<omnvar, Omnvar, ASSET_TYPE_OMNVAR>
	{
	public:
		static constexpr auto folder = "omnvar";
		static constexpr auto extension = ".omnvarb";

		template <typename Walk>
		static void walk(Walk walk, Omnvar& asset);
	};

	extern template class walked_asset<omnvar, Omnvar, ASSET_TYPE_OMNVAR>;

	class bulletcracksfx : public walked_asset<bulletcracksfx, BulletCrackSfx, ASSET_TYPE_BULLETCRACKSFX>
	{
	public:
		static constexpr auto folder = "bulletcracksfx";
		static constexpr auto extension = ".bulletcracksfxb";

		template <typename Walk>
		static void walk(Walk walk, BulletCrackSfx& asset);
	};

	extern template class walked_asset<bulletcracksfx, BulletCrackSfx, ASSET_TYPE_BULLETCRACKSFX>;

	class heatmapradar : public walked_asset<heatmapradar, Heatmapradar, ASSET_TYPE_HEATMAPRADAR>
	{
	public:
		static constexpr auto folder = "heatmapradar";
		static constexpr auto extension = ".heatmapradarb";

		template <typename Walk>
		static void walk(Walk walk, Heatmapradar& asset);
	};

	extern template class walked_asset<heatmapradar, Heatmapradar, ASSET_TYPE_HEATMAPRADAR>;

	class unlockfeeditem : public walked_asset<unlockfeeditem, Unlockfeeditem, ASSET_TYPE_UNLOCKFEEDITEM>
	{
	public:
		static constexpr auto folder = "unlockfeeditem";
		static constexpr auto extension = ".unlockfeeditemb";

		template <typename Walk>
		static void walk(Walk walk, Unlockfeeditem& asset);
	};

	extern template class walked_asset<unlockfeeditem, Unlockfeeditem, ASSET_TYPE_UNLOCKFEEDITEM>;

	class codcastergameplaystat : public walked_asset<codcastergameplaystat, Codcastergameplaystat, ASSET_TYPE_CODCASTERGAMEPLAYSTAT>
	{
	public:
		static constexpr auto folder = "codcastergameplaystat";
		static constexpr auto extension = ".codcastergameplaystatb";

		template <typename Walk>
		static void walk(Walk walk, Codcastergameplaystat& asset);
	};

	extern template class walked_asset<codcastergameplaystat, Codcastergameplaystat, ASSET_TYPE_CODCASTERGAMEPLAYSTAT>;

	class sndchannels : public walked_asset<sndchannels, Sndchannels, ASSET_TYPE_SNDCHANNELS>
	{
	public:
		static constexpr auto folder = "sndchannels";
		static constexpr auto extension = ".sndchannelsb";

		template <typename Walk>
		static void walk(Walk walk, Sndchannels& asset);
	};

	extern template class walked_asset<sndchannels, Sndchannels, ASSET_TYPE_SNDCHANNELS>;

	class omnvarlist : public walked_asset<omnvarlist, Omnvarlist, ASSET_TYPE_OMNVARLIST>
	{
	public:
		static constexpr auto folder = "omnvarlist";
		static constexpr auto extension = ".omnvarlistb";

		template <typename Walk>
		static void walk(Walk walk, Omnvarlist& asset);
	};

	extern template class walked_asset<omnvarlist, Omnvarlist, ASSET_TYPE_OMNVARLIST>;

	class materialfloattable : public walked_asset<materialfloattable, MaterialFloatTable, ASSET_TYPE_MATERIALFLOATTABLE>
	{
	public:
		static constexpr auto folder = "materialfloattable";
		static constexpr auto extension = ".materialfloattableb";

		template <typename Walk>
		static void walk(Walk walk, MaterialFloatTable& asset);
	};

	extern template class walked_asset<materialfloattable, MaterialFloatTable, ASSET_TYPE_MATERIALFLOATTABLE>;

	class hyperposegamefeatures : public walked_asset<hyperposegamefeatures, Hyperposegamefeatures, ASSET_TYPE_HYPERPOSEGAMEFEATURES>
	{
	public:
		static constexpr auto folder = "hyperposegamefeatures";
		static constexpr auto extension = ".hyperposegamefeaturesb";

		template <typename Walk>
		static void walk(Walk walk, Hyperposegamefeatures& asset);
	};

	extern template class walked_asset<hyperposegamefeatures, Hyperposegamefeatures, ASSET_TYPE_HYPERPOSEGAMEFEATURES>;

	class grenadeutilityspec : public walked_asset<grenadeutilityspec, Grenadeutilityspec, ASSET_TYPE_GRENADEUTILITYSPEC>
	{
	public:
		static constexpr auto folder = "grenadeutilityspec";
		static constexpr auto extension = ".grenadeutilityspecb";

		template <typename Walk>
		static void walk(Walk walk, Grenadeutilityspec& asset);
	};

	extern template class walked_asset<grenadeutilityspec, Grenadeutilityspec, ASSET_TYPE_GRENADEUTILITYSPEC>;

	class footstepdecaldescription : public walked_asset<footstepdecaldescription, FootstepDecalDescription, ASSET_TYPE_FOOTSTEPDECALDESCRIPTION>
	{
	public:
		static constexpr auto folder = "footstepdecaldescription";
		static constexpr auto extension = ".footstepdecaldescriptionb";

		template <typename Walk>
		static void walk(Walk walk, FootstepDecalDescription& asset);
	};

	extern template class walked_asset<footstepdecaldescription, FootstepDecalDescription, ASSET_TYPE_FOOTSTEPDECALDESCRIPTION>;

	class vehiclerevsfx : public walked_asset<vehiclerevsfx, Vehiclerevsfx, ASSET_TYPE_VEHICLEREVSFX>
	{
	public:
		static constexpr auto folder = "vehiclerevsfx";
		static constexpr auto extension = ".vehiclerevsfxb";

		template <typename Walk>
		static void walk(Walk walk, Vehiclerevsfx& asset);
	};

	extern template class walked_asset<vehiclerevsfx, Vehiclerevsfx, ASSET_TYPE_VEHICLEREVSFX>;

	class foliagevfxtable : public walked_asset<foliagevfxtable, Foliagevfxtable, ASSET_TYPE_FOLIAGEVFXTABLE>
	{
	public:
		static constexpr auto folder = "foliagevfxtable";
		static constexpr auto extension = ".foliagevfxtableb";

		template <typename Walk>
		static void walk(Walk walk, Foliagevfxtable& asset);
	};

	extern template class walked_asset<foliagevfxtable, Foliagevfxtable, ASSET_TYPE_FOLIAGEVFXTABLE>;

	class turretshootstyle : public walked_asset<turretshootstyle, TurretShootStyle, ASSET_TYPE_TURRETSHOOTSTYLE>
	{
	public:
		static constexpr auto folder = "turretshootstyle";
		static constexpr auto extension = ".turretshootstyleb";

		template <typename Walk>
		static void walk(Walk walk, TurretShootStyle& asset);
	};

	extern template class walked_asset<turretshootstyle, TurretShootStyle, ASSET_TYPE_TURRETSHOOTSTYLE>;

	class foliageimpactfxtable : public walked_asset<foliageimpactfxtable, FoliageImpactFxTable, ASSET_TYPE_FOLIAGEIMPACTFXTABLE>
	{
	public:
		static constexpr auto folder = "foliageimpactfxtable";
		static constexpr auto extension = ".foliageimpactfxtableb";

		template <typename Walk>
		static void walk(Walk walk, FoliageImpactFxTable& asset);
	};

	extern template class walked_asset<foliageimpactfxtable, FoliageImpactFxTable, ASSET_TYPE_FOLIAGEIMPACTFXTABLE>;

	class builddigest : public walked_asset<builddigest, Builddigest, ASSET_TYPE_BUILDDIGEST>
	{
	public:
		static constexpr auto folder = "builddigest";
		static constexpr auto extension = ".builddigestb";

		template <typename Walk>
		static void walk(Walk walk, Builddigest& asset);
	};

	extern template class walked_asset<builddigest, Builddigest, ASSET_TYPE_BUILDDIGEST>;

	class perk : public walked_asset<perk, Perk, ASSET_TYPE_PERK>
	{
	public:
		static constexpr auto folder = "perk";
		static constexpr auto extension = ".perkb";

		template <typename Walk>
		static void walk(Walk walk, Perk& asset);
	};

	extern template class walked_asset<perk, Perk, ASSET_TYPE_PERK>;

	class gunnyarchetype : public walked_asset<gunnyarchetype, Gunnyarchetype, ASSET_TYPE_GUNNYARCHETYPE>
	{
	public:
		static constexpr auto folder = "gunnyarchetype";
		static constexpr auto extension = ".gunnyarchetypeb";

		template <typename Walk>
		static void walk(Walk walk, Gunnyarchetype& asset);
	};

	extern template class walked_asset<gunnyarchetype, Gunnyarchetype, ASSET_TYPE_GUNNYARCHETYPE>;

	class weatherlayer : public walked_asset<weatherlayer, WeatherLayer, ASSET_TYPE_WEATHERLAYER>
	{
	public:
		static constexpr auto folder = "weatherlayer";
		static constexpr auto extension = ".weatherlayerb";

		template <typename Walk>
		static void walk(Walk walk, WeatherLayer& asset);
	};

	extern template class walked_asset<weatherlayer, WeatherLayer, ASSET_TYPE_WEATHERLAYER>;

	class bloodtraildecaldescription : public walked_asset<bloodtraildecaldescription, BloodTrailDecalDescription, ASSET_TYPE_BLOODTRAILDECALDESCRIPTION>
	{
	public:
		static constexpr auto folder = "bloodtraildecaldescription";
		static constexpr auto extension = ".bloodtraildecaldescriptionb";

		template <typename Walk>
		static void walk(Walk walk, BloodTrailDecalDescription& asset);
	};

	extern template class walked_asset<bloodtraildecaldescription, BloodTrailDecalDescription, ASSET_TYPE_BLOODTRAILDECALDESCRIPTION>;

	class pathdatatools : public walked_asset<pathdatatools, Pathdatatools, ASSET_TYPE_PATHDATATOOLS>
	{
	public:
		static constexpr auto folder = "pathdatatools";
		static constexpr auto extension = ".pathdatatoolsb";

		template <typename Walk>
		static void walk(Walk walk, Pathdatatools& asset);
	};

	extern template class walked_asset<pathdatatools, Pathdatatools, ASSET_TYPE_PATHDATATOOLS>;

	class weatherlayermask : public walked_asset<weatherlayermask, WeatherLayerMask, ASSET_TYPE_WEATHERLAYERMASK>
	{
	public:
		static constexpr auto folder = "weatherlayermask";
		static constexpr auto extension = ".weatherlayermaskb";

		template <typename Walk>
		static void walk(Walk walk, WeatherLayerMask& asset);
	};

	extern template class walked_asset<weatherlayermask, WeatherLayerMask, ASSET_TYPE_WEATHERLAYERMASK>;

	class gamemodeinit : public walked_asset<gamemodeinit, Gamemodeinit, ASSET_TYPE_GAMEMODEINIT>
	{
	public:
		static constexpr auto folder = "gamemodeinit";
		static constexpr auto extension = ".gamemodeinitb";

		template <typename Walk>
		static void walk(Walk walk, Gamemodeinit& asset);
	};

	extern template class walked_asset<gamemodeinit, Gamemodeinit, ASSET_TYPE_GAMEMODEINIT>;

	class projectinit : public walked_asset<projectinit, Projectinit, ASSET_TYPE_PROJECTINIT>
	{
	public:
		static constexpr auto folder = "projectinit";
		static constexpr auto extension = ".projectinitb";

		template <typename Walk>
		static void walk(Walk walk, Projectinit& asset);
	};

	extern template class walked_asset<projectinit, Projectinit, ASSET_TYPE_PROJECTINIT>;

	class fastfilemodule : public walked_asset<fastfilemodule, FastFileModule, ASSET_TYPE_FASTFILEMODULE>
	{
	public:
		static constexpr auto folder = "fastfilemodule";
		static constexpr auto extension = ".fastfilemoduleb";

		template <typename Walk>
		static void walk(Walk walk, FastFileModule& asset);
	};

	extern template class walked_asset<fastfilemodule, FastFileModule, ASSET_TYPE_FASTFILEMODULE>;

	class glassmaterialsettings : public walked_asset<glassmaterialsettings, Glassmaterialsettings, ASSET_TYPE_GLASSMATERIALSETTINGS>
	{
	public:
		static constexpr auto folder = "glassmaterialsettings";
		static constexpr auto extension = ".glassmaterialsettingsb";

		template <typename Walk>
		static void walk(Walk walk, Glassmaterialsettings& asset);
	};

	extern template class walked_asset<glassmaterialsettings, Glassmaterialsettings, ASSET_TYPE_GLASSMATERIALSETTINGS>;

	class visualscript : public walked_asset<visualscript, Visualscript, ASSET_TYPE_VISUALSCRIPT>
	{
	public:
		static constexpr auto folder = "visualscript";
		static constexpr auto extension = ".visualscriptb";

		template <typename Walk>
		static void walk(Walk walk, Visualscript& asset);
	};

	extern template class walked_asset<visualscript, Visualscript, ASSET_TYPE_VISUALSCRIPT>;

	class gamemodefeatureflags : public walked_asset<gamemodefeatureflags, Gamemodefeatureflags, ASSET_TYPE_GAMEMODEFEATUREFLAGS>
	{
	public:
		static constexpr auto folder = "gamemodefeatureflags";
		static constexpr auto extension = ".gamemodefeatureflagsb";

		template <typename Walk>
		static void walk(Walk walk, Gamemodefeatureflags& asset);
	};

	extern template class walked_asset<gamemodefeatureflags, Gamemodefeatureflags, ASSET_TYPE_GAMEMODEFEATUREFLAGS>;

	class gamemodescenario : public walked_asset<gamemodescenario, Gamemodescenario, ASSET_TYPE_GAMEMODESCENARIO>
	{
	public:
		static constexpr auto folder = "gamemodescenario";
		static constexpr auto extension = ".gamemodescenariob";

		template <typename Walk>
		static void walk(Walk walk, Gamemodescenario& asset);
	};

	extern template class walked_asset<gamemodescenario, Gamemodescenario, ASSET_TYPE_GAMEMODESCENARIO>;

	class weaponarchetype : public walked_asset<weaponarchetype, Weaponarchetype, ASSET_TYPE_WEAPONARCHETYPE>
	{
	public:
		static constexpr auto folder = "weaponarchetype";
		static constexpr auto extension = ".weaponarchetypeb";

		template <typename Walk>
		static void walk(Walk walk, Weaponarchetype& asset);
	};

	extern template class walked_asset<weaponarchetype, Weaponarchetype, ASSET_TYPE_WEAPONARCHETYPE>;

	class notifgroup : public walked_asset<notifgroup, Notifgroup, ASSET_TYPE_NOTIFGROUP>
	{
	public:
		static constexpr auto folder = "notifgroup";
		static constexpr auto extension = ".notifgroupb";

		template <typename Walk>
		static void walk(Walk walk, Notifgroup& asset);
	};

	extern template class walked_asset<notifgroup, Notifgroup, ASSET_TYPE_NOTIFGROUP>;

	class operatorvoicepackage : public walked_global_asset<operatorvoicepackage, Operatorvoicepackage, ASSET_TYPE_OPERATORVOICEPACKAGE>
	{
	public:
		static constexpr auto folder = "operatorvoicepackage";
		static constexpr auto file_name = "operatorvoicepackage";
		static constexpr auto extension = ".operatorvoicepackageb";

		template <typename Walk>
		static void walk(Walk walk, Operatorvoicepackage& asset);
	};

	extern template class walked_global_asset<operatorvoicepackage, Operatorvoicepackage, ASSET_TYPE_OPERATORVOICEPACKAGE>;

	class rgblogitechprofile : public walked_asset<rgblogitechprofile, Rgblogitechprofile, ASSET_TYPE_RGBLOGITECHPROFILE>
	{
	public:
		static constexpr auto folder = "rgblogitechprofile";
		static constexpr auto extension = ".rgblogitechprofileb";

		template <typename Walk>
		static void walk(Walk walk, Rgblogitechprofile& asset);
	};

	extern template class walked_asset<rgblogitechprofile, Rgblogitechprofile, ASSET_TYPE_RGBLOGITECHPROFILE>;

	class indexedlisttypedev : public walked_asset<indexedlisttypedev, Indexedlisttypedev, ASSET_TYPE_INDEXEDLISTTYPEDEV>
	{
	public:
		static constexpr auto folder = "indexedlisttypedev";
		static constexpr auto extension = ".indexedlisttypedevb";

		template <typename Walk>
		static void walk(Walk walk, Indexedlisttypedev& asset);
	};

	extern template class walked_asset<indexedlisttypedev, Indexedlisttypedev, ASSET_TYPE_INDEXEDLISTTYPEDEV>;

	class sndbreathsettings : public walked_asset<sndbreathsettings, Sndbreathsettings, ASSET_TYPE_SNDBREATHSETTINGS>
	{
	public:
		static constexpr auto folder = "sndbreathsettings";
		static constexpr auto extension = ".sndbreathsettingsb";

		template <typename Walk>
		static void walk(Walk walk, Sndbreathsettings& asset);
	};

	extern template class walked_asset<sndbreathsettings, Sndbreathsettings, ASSET_TYPE_SNDBREATHSETTINGS>;

	class xlens : public walked_asset<xlens, Xlens, ASSET_TYPE_XLENS>
	{
	public:
		static constexpr auto folder = "xlens";
		static constexpr auto extension = ".xlensb";

		template <typename Walk>
		static void walk(Walk walk, Xlens& asset);
	};

	extern template class walked_asset<xlens, Xlens, ASSET_TYPE_XLENS>;

	class sndhdrsettings : public walked_asset<sndhdrsettings, Sndhdrsettings, ASSET_TYPE_SNDHDRSETTINGS>
	{
	public:
		static constexpr auto folder = "sndhdrsettings";
		static constexpr auto extension = ".sndhdrsettingsb";

		template <typename Walk>
		static void walk(Walk walk, Sndhdrsettings& asset);
	};

	extern template class walked_asset<sndhdrsettings, Sndhdrsettings, ASSET_TYPE_SNDHDRSETTINGS>;

	class sndhdrloudness : public walked_asset<sndhdrloudness, Sndhdrloudness, ASSET_TYPE_SNDHDRLOUDNESS>
	{
	public:
		static constexpr auto folder = "sndhdrloudness";
		static constexpr auto extension = ".sndhdrloudnessb";

		template <typename Walk>
		static void walk(Walk walk, Sndhdrloudness& asset);
	};

	extern template class walked_asset<sndhdrloudness, Sndhdrloudness, ASSET_TYPE_SNDHDRLOUDNESS>;

	class weaponwearable : public walked_asset<weaponwearable, WeaponWearable, ASSET_TYPE_WEAPONWEARABLE>
	{
	public:
		static constexpr auto folder = "weaponwearable";
		static constexpr auto extension = ".weaponwearableb";

		template <typename Walk>
		static void walk(Walk walk, WeaponWearable& asset);
	};

	extern template class walked_asset<weaponwearable, WeaponWearable, ASSET_TYPE_WEAPONWEARABLE>;

	class operatorbonesync : public walked_asset<operatorbonesync, Operatorbonesync, ASSET_TYPE_OPERATORBONESYNC>
	{
	public:
		static constexpr auto folder = "operatorbonesync";
		static constexpr auto extension = ".operatorbonesyncb";

		template <typename Walk>
		static void walk(Walk walk, Operatorbonesync& asset);
	};

	extern template class walked_asset<operatorbonesync, Operatorbonesync, ASSET_TYPE_OPERATORBONESYNC>;

	class metabonelist : public walked_asset<metabonelist, Metabonelist, ASSET_TYPE_METABONELIST>
	{
	public:
		static constexpr auto folder = "metabonelist";
		static constexpr auto extension = ".metabonelistb";

		template <typename Walk>
		static void walk(Walk walk, Metabonelist& asset);
	};

	extern template class walked_asset<metabonelist, Metabonelist, ASSET_TYPE_METABONELIST>;

	class sndtagmanager : public walked_asset<sndtagmanager, Sndtagmanager, ASSET_TYPE_SNDTAGMANAGER>
	{
	public:
		static constexpr auto folder = "sndtagmanager";
		static constexpr auto extension = ".sndtagmanagerb";

		template <typename Walk>
		static void walk(Walk walk, Sndtagmanager& asset);
	};

	extern template class walked_asset<sndtagmanager, Sndtagmanager, ASSET_TYPE_SNDTAGMANAGER>;

	class spikeprofilerconfig : public walked_asset<spikeprofilerconfig, Spikeprofilerconfig, ASSET_TYPE_SPIKEPROFILERCONFIG>
	{
	public:
		static constexpr auto folder = "spikeprofilerconfig";
		static constexpr auto extension = ".spikeprofilerconfigb";

		template <typename Walk>
		static void walk(Walk walk, Spikeprofilerconfig& asset);
	};

	extern template class walked_asset<spikeprofilerconfig, Spikeprofilerconfig, ASSET_TYPE_SPIKEPROFILERCONFIG>;

	class spikeprofilersettings : public walked_asset<spikeprofilersettings, Spikeprofilersettings, ASSET_TYPE_SPIKEPROFILERSETTINGS>
	{
	public:
		static constexpr auto folder = "spikeprofilersettings";
		static constexpr auto extension = ".spikeprofilersettingsb";

		template <typename Walk>
		static void walk(Walk walk, Spikeprofilersettings& asset);
	};

	extern template class walked_asset<spikeprofilersettings, Spikeprofilersettings, ASSET_TYPE_SPIKEPROFILERSETTINGS>;

	class posematchingtransitionset : public walked_asset<posematchingtransitionset, PoseMatchingTransitionSet, ASSET_TYPE_POSEMATCHINGTRANSITIONSET>
	{
	public:
		static constexpr auto folder = "posematchingtransitionset";
		static constexpr auto extension = ".posematchingtransitionsetb";

		template <typename Walk>
		static void walk(Walk walk, PoseMatchingTransitionSet& asset);
	};

	extern template class walked_asset<posematchingtransitionset, PoseMatchingTransitionSet, ASSET_TYPE_POSEMATCHINGTRANSITIONSET>;

	class mlmodel : public walked_asset<mlmodel, MLModel, ASSET_TYPE_MLMODEL>
	{
	public:
		static constexpr auto folder = "mlmodel";
		static constexpr auto extension = ".mlmodelb";

		template <typename Walk>
		static void walk(Walk walk, MLModel& asset);
	};

	extern template class walked_asset<mlmodel, MLModel, ASSET_TYPE_MLMODEL>;

	class unlockfeedconfig : public walked_asset<unlockfeedconfig, UnlockFeedConfig, ASSET_TYPE_UNLOCKFEEDCONFIG>
	{
	public:
		static constexpr auto folder = "unlockfeedconfig";
		static constexpr auto extension = ".unlockfeedconfigb";

		template <typename Walk>
		static void walk(Walk walk, UnlockFeedConfig& asset);
	};

	extern template class walked_asset<unlockfeedconfig, UnlockFeedConfig, ASSET_TYPE_UNLOCKFEEDCONFIG>;

	class sndcontext : public walked_asset<sndcontext, SndContextAsset, ASSET_TYPE_SNDCONTEXT>
	{
	public:
		static constexpr auto folder = "sndcontext";
		static constexpr auto extension = ".sndcontextb";

		template <typename Walk>
		static void walk(Walk walk, SndContextAsset& asset);
	};

	extern template class walked_asset<sndcontext, SndContextAsset, ASSET_TYPE_SNDCONTEXT>;

	class ecsasset : public walked_asset<ecsasset, EcsAsset, ASSET_TYPE_ECSASSET>
	{
	public:
		static constexpr auto folder = "ecsasset";
		static constexpr auto extension = ".ecsassetb";

		template <typename Walk>
		static void walk(Walk walk, EcsAsset& asset);
	};

	extern template class walked_asset<ecsasset, EcsAsset, ASSET_TYPE_ECSASSET>;

	class cinematicscene : public walked_asset<cinematicscene, CinematicScene, ASSET_TYPE_CINEMATICSCENE>
	{
	public:
		static constexpr auto folder = "cinematicscene";
		static constexpr auto extension = ".cinematicsceneb";

		template <typename Walk>
		static void walk(Walk walk, CinematicScene& asset);
	};

	extern template class walked_asset<cinematicscene, CinematicScene, ASSET_TYPE_CINEMATICSCENE>;
}
