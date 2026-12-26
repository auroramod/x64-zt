#include <std_include.hpp>
#include "../include.hpp"
#include "sound.hpp"

#include <formats/archives/iwd.hpp>
#include <formats/audio/flac.hpp>
#include <formats/audio/mp3.hpp>

#include <iw6/assets/sound.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace sound
	{
		namespace
		{
			std::string remove_extension(const std::string& filename)
			{
				const auto last_dot = filename.find_last_of('.');
				if (last_dot == std::string::npos)
				{
					return filename;
				}

				return filename.substr(0, last_dot);
			}

			void dump_streamed_sound(const std::string& path, const std::function<std::string(const char* filename)>& get_streamed_sound_data)
			{
				auto dest_path = std::format("loaded_sound/{}", path);
				auto data = get_streamed_sound_data(std::format("sound/{}", path).data());
				if (data.empty())
				{
					ZONETOOL_WARNING("Streamed sound \"%s\" is not in the iwd files", path.data());
					return;
				}

				if (path.ends_with(".mp3"))
				{
					const auto wav = zonetool::mp3::decode(data);
					if (!wav)
					{
						ZONETOOL_WARNING("Streamed sound \"%s\" is not decoded", path.data());
						return;
					}

					data = zonetool::audio::write_wav(wav->format, wav->samples);
					dest_path = remove_extension(dest_path) + ".wav";
				}

				filesystem::file dest_file(dest_path);
				dest_file.open("wb");
				dest_file.write(data);
				dest_file.close();
			}

			bool is_track_channel(const unsigned int channel)
			{
				return channel == SND_CHANNEL_AMBIENT || channel == SND_CHANNEL_MUSIC || channel == SND_CHANNEL_MUSICNOPAUSE;
			}

			unsigned int dump_track(const std::string& path, const std::function<std::string(const char* filename)>& get_streamed_sound_data)
			{
				const auto data = get_streamed_sound_data(std::format("sound/{}", path).data());
				const auto wav = path.ends_with(".mp3") ? zonetool::mp3::decode(data) : zonetool::audio::read_wav(data);
				const auto flac = wav ? zonetool::flac::encode(*wav) : std::nullopt;
				if (!flac)
				{
					ZONETOOL_WARNING("Streamed sound \"%s\" is not converted, the track is silent", path.data());
					return 0;
				}

				filesystem::file file(std::format("streamed_sound/{}.flac", remove_extension(path)));
				file.open("wb");
				file.write(*flac);
				file.close();

				const auto frame_count = wav->samples.size() / wav->format.block_align;
				return static_cast<unsigned int>(frame_count * 1000 / wav->format.sample_rate);
			}
		}

		zonetool::iw6::SoundChannel channel_to_channel_index[zonetool::iw5::SoundChannel::SND_CHANNEL_COUNT]
		{
			zonetool::iw6::SoundChannel::SND_CHANNEL_PHYSICS,	//SND_CHANNEL_PHYSICS,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AMBDIST1,	//SND_CHANNEL_AMBDIST1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AMBDIST2,	//SND_CHANNEL_AMBDIST2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ALARM,	//SND_CHANNEL_ALARM,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO,	//SND_CHANNEL_AUTO,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO2,	//SND_CHANNEL_AUTO2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO2D,	//SND_CHANNEL_AUTO2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTODOG,	//SND_CHANNEL_AUTODOG,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSIONDIST1,	//SND_CHANNEL_EXPLOSIONDIST1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSIONDIST2,	//SND_CHANNEL_EXPLOSIONDIST2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSIVEIMPACT,	//SND_CHANNEL_EXPLOSIVEIMPACT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ELEMENT,	//SND_CHANNEL_ELEMENT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ELEMENT_INT,	//SND_CHANNEL_ELEMENT_INT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ELEMENT_EXT,	//SND_CHANNEL_ELEMENT_EXT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_BULLETIMPACT,	//SND_CHANNEL_BULLETIMPACT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_BULLETFLESH1,	//SND_CHANNEL_BULLETFLESH1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_BULLETFLESH2,	//SND_CHANNEL_BULLETFLESH2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO,	//SND_CHANNEL_BULLETWHIZBY,
			zonetool::iw6::SoundChannel::SND_CHANNEL_VEHICLE,	//SND_CHANNEL_VEHICLE,
			zonetool::iw6::SoundChannel::SND_CHANNEL_VEHICLELIMITED,	//SND_CHANNEL_VEHICLELIMITED,
			zonetool::iw6::SoundChannel::SND_CHANNEL_MENU,	//SND_CHANNEL_MENU,
			zonetool::iw6::SoundChannel::SND_CHANNEL_BODY,	//SND_CHANNEL_BODY,
			zonetool::iw6::SoundChannel::SND_CHANNEL_BODY2D,	//SND_CHANNEL_BODY2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_RELOAD,	//SND_CHANNEL_RELOAD,
			zonetool::iw6::SoundChannel::SND_CHANNEL_RELOAD2D,	//SND_CHANNEL_RELOAD2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ITEM,	//SND_CHANNEL_ITEM,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSION1,	//SND_CHANNEL_EXPLOSION1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSION2,	//SND_CHANNEL_EXPLOSION2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSION3,	//SND_CHANNEL_EXPLOSION3,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSION4,	//SND_CHANNEL_EXPLOSION4,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EXPLOSION5,	//SND_CHANNEL_EXPLOSION5,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EFFECTS1,	//SND_CHANNEL_EFFECTS1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EFFECTS2,	//SND_CHANNEL_EFFECTS2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EFFECTS3,	//SND_CHANNEL_EFFECTS3,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EFFECTS2D1,	//SND_CHANNEL_EFFECTS2D1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_EFFECTS2D2,	//SND_CHANNEL_EFFECTS2D2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_NORESTRICT,	//SND_CHANNEL_NORESTRICT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_NORESTRICT2D,	//SND_CHANNEL_NORESTRICT2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AIRCRAFT,	//SND_CHANNEL_AIRCRAFT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_VEHICLE2D,	//SND_CHANNEL_VEHICLE2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_WEAPON_DIST,	//SND_CHANNEL_WEAPON_DIST,
			zonetool::iw6::SoundChannel::SND_CHANNEL_WEAPON_MID,	//SND_CHANNEL_WEAPON_MID,
			zonetool::iw6::SoundChannel::SND_CHANNEL_WEAPON,	//SND_CHANNEL_WEAPON,
			zonetool::iw6::SoundChannel::SND_CHANNEL_WEAPON2D,	//SND_CHANNEL_WEAPON2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_NONSHOCK,	//SND_CHANNEL_NONSHOCK,
			zonetool::iw6::SoundChannel::SND_CHANNEL_NONSHOCK2,	//SND_CHANNEL_NONSHOCK2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO,	//SND_CHANNEL_GRONDO3D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO,	//SND_CHANNEL_GRONDO2D,
			zonetool::iw6::SoundChannel::SND_CHANNEL_VOICE,		//SND_CHANNEL_VOICE,
			zonetool::iw6::SoundChannel::SND_CHANNEL_LOCAL,	//SND_CHANNEL_LOCAL,
			zonetool::iw6::SoundChannel::SND_CHANNEL_LOCAL2,	//SND_CHANNEL_LOCAL2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_LOCAL3,	//SND_CHANNEL_LOCAL3,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AMBIENT,	//SND_CHANNEL_AMBIENT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_HURT,	//SND_CHANNEL_HURT,
			zonetool::iw6::SoundChannel::SND_CHANNEL_PLAYER1,	//SND_CHANNEL_PLAYER1,
			zonetool::iw6::SoundChannel::SND_CHANNEL_PLAYER2,	//SND_CHANNEL_PLAYER2,
			zonetool::iw6::SoundChannel::SND_CHANNEL_MUSIC,		//SND_CHANNEL_MUSIC,
			zonetool::iw6::SoundChannel::SND_CHANNEL_MUSICNOPAUSE,		//SND_CHANNEL_MUSICNOPAUSE,
			zonetool::iw6::SoundChannel::SND_CHANNEL_MISSION,	//SND_CHANNEL_MISSION,
			zonetool::iw6::SoundChannel::SND_CHANNEL_AUTO,	//SND_CHANNEL_CRITICAL,
			zonetool::iw6::SoundChannel::SND_CHANNEL_ANNOUNCER,	//SND_CHANNEL_ANNOUNCER,
			zonetool::iw6::SoundChannel::SND_CHANNEL_SHELLSHOCK,	//SND_CHANNEL_SHELLSHOCK,
		};

		zonetool::iw6::SoundVolMod volmod_to_volmod_index[zonetool::iw5::SoundVolMod::SND_VOLMOD_COUNT]
		{
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEY,	//SND_VOLMOD_FOLEY,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPNAI,	//SND_VOLMOD_WPNAI,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPNPLYR,	//SND_VOLMOD_WPNPLYR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_HUD,		//SND_VOLMOD_HUD,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_INTERFACE,	//SND_VOLMOD_INTERFACE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_INTERFACE_MUSIC,	//SND_VOLMOD_INTERFACE_MUSIC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_MUSIC,	//SND_VOLMOD_MUSIC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_MUSIC_EMITTER,	//SND_VOLMOD_MUSIC_EMITTER,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_AMBIENCE,	//SND_VOLMOD_AMBIENCE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_AMBIENCE_DIST,	//SND_VOLMOD_AMBIENCE_DIST,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_ELEMENT,	//SND_VOLMOD_ELEMENT,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EMITTER,	//SND_VOLMOD_EMITTER,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_PHYSICS,	//SND_VOLMOD_PHYSICS,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_BODYFALL,	//SND_VOLMOD_BODYFALL,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEY_PLR,	//SND_VOLMOD_FOLEY_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEYMP_PLR,	//SND_VOLMOD_FOLEYMP_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEY_NPC,	//SND_VOLMOD_FOLEY_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEYMP_NPC,	//SND_VOLMOD_FOLEYMP_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEY_WPN_PLR,	//SND_VOLMOD_FOLEY_WPN_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOLEY_WPN_NPC,	//SND_VOLMOD_FOLEY_WPN_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOOTSTEP_PLR,	//SND_VOLMOD_FOOTSTEPS_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOOTSTEP_NPC,	//SND_VOLMOD_FOOTSTEPS_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOOTSTEPMP_PLR,	//SND_VOLMOD_FOOTSTEPMP_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FOOTSTEPMP_NPC,	//SND_VOLMOD_FOOTSTEPMP_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_MELEE_PLR,	//SND_VOLMOD_MELEE_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_MELEE_NPC,	//SND_VOLMOD_MELEE_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_CHATTERAL,	//SND_VOLMOD_CHATTERAL,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_CHATTERAL,	//SND_VOLMOD_CHATTERRAX,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_REACTIONAL,	//SND_VOLMOD_REACTIONAL,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_REACTIONAL,	//SND_VOLMOD_REACTIONALMAX,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VOICEOVER,	//SND_VOLMOD_VOICEOVER,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VOICEOVER_RADIO,	//SND_VOLMOD_VOICEOVER_RADIO,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VOICEOVER_CRITICAL,	//SND_VOLMOD_VOICEOVER_CRITICAL,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VOICEOVER_AMB,	//SND_VOLMOD_VOICEOVER_AMB,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_DESTRUCT,	//SND_VOLMOD_DESTRUCT,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EXPLOSION,	//SND_VOLMOD_EXPLOSION,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EXPLOSION_GRENADE,	//SND_VOLMOD_EXPLOSION_GRENADE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EXPLOSION_FLASHBANG,	//SND_VOLMOD_EXPLOSION_FLASHBANG,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EXPLOSION_ROCKET,	//SND_VOLMOD_EXPLOSION_ROCKET,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_EXPLOSION_CAR,	//SND_VOLMOD_EXPLOSION_CAR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACT,	//SND_VOLMOD_IMPACT,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACT_PLR,	//SND_VOLMOD_IMPACT_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACT_NPC,	//SND_VOLMOD_IMPACT_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACTMP,	//SND_VOLMOD_IMPACTMP,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACTMP_PLR,	//SND_VOLMOD_IMPACTMP_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_IMPACTMP_NPC,	//SND_VOLMOD_IMPACTMP_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WHIZBY,	//SND_VOLMOD_WHIZBY,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WHIZBYMP,	//SND_VOLMOD_WHIZBYMP,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VEHICLE_PLR,	//SND_VOLMOD_VEHICLE_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VEHICLE_NPC,	//SND_VOLMOD_VEHICLE_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VEHICLE_WPN_PLR,	//SND_VOLMOD_VEHICLE_WPN_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VEHICLE_WPN_NPC,	//SND_VOLMOD_VEHICLE_WPN_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_VEHICLE,	//SND_VOLMOD_VEHICLE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_GRENADEBOUNCE,	//SND_VOLMOD_GRENADEBOUNCE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_GRENADEBOUNCEMP,	//SND_VOLMOD_GRENADEBOUNCEMP,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SHELLCASINGS,	//SND_VOLMOD_SHELLCASINGS,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SHELLCASINGSMP,	//SND_VOLMOD_SHELLCASINGSMP,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPN_PLR,	//SND_VOLMOD_WPN_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPNMP_PLR,	//SND_VOLMOD_WPNMP_PLR,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPN_NPC,	//SND_VOLMOD_WPN_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPNMP_NPC,	//SND_VOLMOD_WPNMP_NPC,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPN_PROJECTILE,	//SND_VOLMOD_WPN_PROJECTILE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_WPNMP_PROJECTILE,	//SND_VOLMOD_WPNMP_PROJECTILE,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_NA,	//SND_VOLMOD_NA,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_MAX,	//SND_VOLMOD_MAX,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SCRIPTED1,	//SND_VOLMOD_SCRIPTED1,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SCRIPTED2,	//SND_VOLMOD_SCRIPTED2,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SCRIPTED3,	//SND_VOLMOD_SCRIPTED3,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SCRIPTED4,	//SND_VOLMOD_SCRIPTED4,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_SCRIPTED5,	//SND_VOLMOD_SCRIPTED5,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_FULLVOLUME,	//SND_VOLMOD_FULLVOLUME,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_PERKMP_QUIET,	//SND_VOLMOD_PERKMP_QUIET,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_DEFAULT,	//SND_VOLMOD_LEVEL_AC130,
			zonetool::iw6::SoundVolMod::SND_VOLMOD_DEFAULT,	//SND_VOLMOD_DEFAULT,
		};

		void GenerateIW6SoundAlias(snd_alias_t* alias, zonetool::iw6::snd_alias_t* iw6_alias, utils::memory::allocator& mem, const std::function<std::string(const char* filename)>& get_streamed_sound_data)
		{
			iw6_alias->aliasName = alias->aliasName;
			iw6_alias->subtitle = alias->subtitle;
			iw6_alias->secondaryAliasName = alias->secondaryAliasName;
			iw6_alias->chainAliasName = alias->chainAliasName;

			// todo
			iw6_alias->soundFile;
			iw6_alias->soundFile = mem.allocate<zonetool::iw6::SoundFile>();

			iw6_alias->soundFile->exists = alias->soundFile->exists;
			iw6_alias->soundFile->type = static_cast<zonetool::iw6::snd_alias_type_t>(alias->soundFile->type);

			switch (iw6_alias->soundFile->type)
			{
			case zonetool::iw6::snd_alias_type_t::SAT_LOADED:
			{
				const std::string s_name = alias->soundFile->u.loadSnd->name.get();
				const std::string s_name_no_ext = remove_extension(s_name);

				iw6_alias->soundFile->u.loadSnd = mem.allocate<zonetool::iw6::LoadedSound>();
				iw6_alias->soundFile->u.loadSnd->name = mem.duplicate_string(s_name_no_ext);
				break;
			}
			case zonetool::iw6::snd_alias_type_t::SAT_STREAMED:
			{
				const std::string s_dir = alias->soundFile->u.streamSnd.dir.get();
				const std::string s_name = alias->soundFile->u.streamSnd.name.get();
				const auto path = std::filesystem::path(s_dir + "/" + s_name);

				if (is_track_channel(alias->flags.channel)) // must be streamed (0x14065F8D0)
				{
					auto& stream = iw6_alias->soundFile->u.streamSnd;
					stream.totalMsec = dump_track(path.string(), get_streamed_sound_data);
					stream.filename.info.raw.dir = mem.duplicate_string(s_dir);
					stream.filename.info.raw.name = mem.duplicate_string(remove_extension(s_name));
					break;
				}

				std::string noext_path = remove_extension(path.string());

				iw6_alias->soundFile->type = zonetool::iw6::snd_alias_type_t::SAT_LOADED;
				dump_streamed_sound(path.string(), get_streamed_sound_data);

				iw6_alias->soundFile->u.loadSnd = mem.allocate<zonetool::iw6::LoadedSound>();
				iw6_alias->soundFile->u.loadSnd->name = mem.duplicate_string(noext_path);
				break;
			}
			}

			iw6_alias->mixerGroup = nullptr;

			iw6_alias->volMin = alias->volMin;
			iw6_alias->volMax = alias->volMax;
			iw6_alias->volModIndex = volmod_to_volmod_index[alias->volModIndex];

			iw6_alias->pitchMin = alias->pitchMin;
			iw6_alias->pitchMax = alias->pitchMax;

			iw6_alias->distMin = alias->distMin;
			iw6_alias->distMax = alias->distMax;

			iw6_alias->velocityMin = alias->velocityMin;

			iw6_alias->masterPriority = alias->masterPriority;
			iw6_alias->masterPercentage = alias->masterPercentage;

			iw6_alias->slavePercentage = alias->slavePercentage;

			iw6_alias->probability = alias->probability;

			iw6_alias->sequence = alias->sequence;
			iw6_alias->lfePercentage = alias->lfePercentage;
			iw6_alias->centerPercentage = alias->centerPercentage;
			iw6_alias->startDelay = alias->startDelay;

			auto* default_sndcurve = mem.allocate<zonetool::iw6::SndCurve>();
			default_sndcurve->name = "$default";
			default_sndcurve->isDefault = 1;

			zonetool::iw6::SndCurve* sndcurve = nullptr;
			if (alias->volumeFalloffCurve && *alias->volumeFalloffCurve->filename.get())
			{
				sndcurve = mem.allocate<zonetool::iw6::SndCurve>();
				sndcurve->filename = alias->volumeFalloffCurve->filename;
				sndcurve->isDefault = 0;
				sndcurve->knotCount = alias->volumeFalloffCurve->knotCount;
				memcpy(sndcurve->knots, alias->volumeFalloffCurve->knots, sizeof(float[16][2]));
			}
			else
			{
				sndcurve = default_sndcurve;
			}

			iw6_alias->volumeFalloffCurve = sndcurve;
			iw6_alias->lpfCurve = default_sndcurve;
			iw6_alias->reverbSendCurve = default_sndcurve;

			iw6_alias->speakerMap = nullptr;
			if (alias->speakerMap)
			{
				iw6_alias->speakerMap = mem.allocate<zonetool::iw6::SpeakerMap>();
				iw6_alias->speakerMap->isDefault = alias->speakerMap->isDefault;
				iw6_alias->speakerMap->name = alias->speakerMap->name;

				for (char x = 0; x < 2; x++)
				{
					for (char y = 0; y < 2; y++)
					{
						iw6_alias->speakerMap->channelMaps[x][y].speakerCount = alias->speakerMap->channelMaps[x][y].speakerCount;
						for (char i = 0; i < 6; i++)
						{
							iw6_alias->speakerMap->channelMaps[x][y].speakers[i].speaker = alias->speakerMap->channelMaps[x][y].speakers[i].speaker;
							iw6_alias->speakerMap->channelMaps[x][y].speakers[i].numLevels = alias->speakerMap->channelMaps[x][y].speakers[i].numLevels;
							iw6_alias->speakerMap->channelMaps[x][y].speakers[i].levels[0] = alias->speakerMap->channelMaps[x][y].speakers[i].levels[0];
							iw6_alias->speakerMap->channelMaps[x][y].speakers[i].levels[1] = alias->speakerMap->channelMaps[x][y].speakers[i].levels[1];
						}
					}
				}
			}

			iw6_alias->wetMixOverride = 0.0f;

			iw6_alias->envelopMin = alias->envelopMin;
			iw6_alias->envelopMax = alias->envelopMax;

			iw6_alias->envelopPercentage = alias->envelopPercentage;

			iw6_alias->allowDoppler = 0;
			iw6_alias->dopplerPreset = nullptr;

			// convert flags
			zonetool::iw6::SoundAliasFlags iw6_flags{ 0 };
			zonetool::iw5::SoundAliasFlags iw5_flags{ 0 };

			iw6_flags.intValue = 0;
			iw5_flags.intValue = alias->flags.intValue;

			// IW6 struct may be wrong?
			iw6_flags.packed.looping = iw5_flags.looping;
			iw6_flags.packed.isMaster = iw5_flags.isMaster;
			iw6_flags.packed.isSlave = iw5_flags.isSlave;
			iw6_flags.packed.fullDryLevel = iw5_flags.fullDryLevel;
			iw6_flags.packed.noWetLevel = iw5_flags.noWetLevel;
			iw6_flags.packed.type = iw6_alias->soundFile->type; //iw5_flags.type;
			iw6_flags.packed.channel = channel_to_channel_index[iw5_flags.channel];
			iw6_flags.packed.randomLooping = iw5_flags.randomLooping;
			iw6_flags.packed.spatialize = iw5_flags.spatialize;

			iw6_alias->flags = iw6_flags.intValue;
		}

		zonetool::iw6::snd_alias_list_t* GenerateIW6Sound(snd_alias_list_t* asset, utils::memory::allocator& mem, const std::function<std::string(const char* filename)>& get_streamed_sound_data)
		{
			auto* iw6_asset = mem.allocate<zonetool::iw6::snd_alias_list_t>();
			iw6_asset->aliasName = asset->aliasName.get();
			
			iw6_asset->count = asset->count;
			iw6_asset->head = mem.allocate_array<zonetool::iw6::snd_alias_t>(iw6_asset->count);
			for (unsigned char i = 0; i < iw6_asset->count; i++)
			{
				GenerateIW6SoundAlias(&asset->head[i], &iw6_asset->head[i], mem, get_streamed_sound_data);
			}

			return iw6_asset;
		}

		zonetool::iw6::snd_alias_list_t* convert(snd_alias_list_t* asset, utils::memory::allocator& allocator, const std::function<std::string(const char* filename)>& get_streamed_sound_data)
		{
			// generate IW6 asset
			return GenerateIW6Sound(asset, allocator, get_streamed_sound_data);
		}

		void dump(snd_alias_list_t* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator, [](const char* filename)
			{
				return iwd::read_file(filename);
			});
			zonetool::iw6::sound::dump(converted_asset);
		}
	}
}
