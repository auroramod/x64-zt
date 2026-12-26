#include <std_include.hpp>

#include "../include.hpp"
#include "sound.hpp"
#include "loadedsound.hpp"
#include "soundcurve.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace sound
	{
		namespace
		{
			zonetool::iw4::SoundChannel convert_channel(const unsigned int channel, const char* alias_name)
			{
				switch (channel)
				{
				case zonetool::iw3::SND_CHANNEL_PHYSICS: return zonetool::iw4::SND_CHANNEL_PHYSICS;
				case zonetool::iw3::SND_CHANNEL_AUTO: return zonetool::iw4::SND_CHANNEL_AUTO;
				case zonetool::iw3::SND_CHANNEL_AUTO2: return zonetool::iw4::SND_CHANNEL_AUTO2;
				case zonetool::iw3::SND_CHANNEL_AUTODOG: return zonetool::iw4::SND_CHANNEL_AUTODOG;
				case zonetool::iw3::SND_CHANNEL_BULLETIMPACT: return zonetool::iw4::SND_CHANNEL_BULLETIMPACT;
				case zonetool::iw3::SND_CHANNEL_BULLETWHIZBY: return zonetool::iw4::SND_CHANNEL_BULLETWHIZBY;
				case zonetool::iw3::SND_CHANNEL_ELEMENT: return zonetool::iw4::SND_CHANNEL_ELEMENT;
				case zonetool::iw3::SND_CHANNEL_AUTO2D: return zonetool::iw4::SND_CHANNEL_AUTO2D;
				case zonetool::iw3::SND_CHANNEL_VEHICLE: return zonetool::iw4::SND_CHANNEL_VEHICLE;
				case zonetool::iw3::SND_CHANNEL_VEHICLELIMITED: return zonetool::iw4::SND_CHANNEL_VEHICLELIMITED;
				case zonetool::iw3::SND_CHANNEL_MENU: return zonetool::iw4::SND_CHANNEL_MENU;
				case zonetool::iw3::SND_CHANNEL_BODY: return zonetool::iw4::SND_CHANNEL_BODY;
				case zonetool::iw3::SND_CHANNEL_BODY2D: return zonetool::iw4::SND_CHANNEL_BODY2D;
				case zonetool::iw3::SND_CHANNEL_RELOAD: return zonetool::iw4::SND_CHANNEL_RELOAD;
				case zonetool::iw3::SND_CHANNEL_RELOAD2D: return zonetool::iw4::SND_CHANNEL_RELOAD2D;
				case zonetool::iw3::SND_CHANNEL_ITEM: return zonetool::iw4::SND_CHANNEL_ITEM;
				case zonetool::iw3::SND_CHANNEL_EFFECTS1: return zonetool::iw4::SND_CHANNEL_EFFECTS1;
				case zonetool::iw3::SND_CHANNEL_EFFECTS2: return zonetool::iw4::SND_CHANNEL_EFFECTS2;
				case zonetool::iw3::SND_CHANNEL_WEAPON: return zonetool::iw4::SND_CHANNEL_WEAPON;
				case zonetool::iw3::SND_CHANNEL_WEAPON2D: return zonetool::iw4::SND_CHANNEL_WEAPON2D;
				case zonetool::iw3::SND_CHANNEL_NONSHOCK: return zonetool::iw4::SND_CHANNEL_NONSHOCK;
				case zonetool::iw3::SND_CHANNEL_VOICE: return zonetool::iw4::SND_CHANNEL_VOICE;
				case zonetool::iw3::SND_CHANNEL_LOCAL: return zonetool::iw4::SND_CHANNEL_LOCAL;
				case zonetool::iw3::SND_CHANNEL_LOCAL2: return zonetool::iw4::SND_CHANNEL_LOCAL2;
				case zonetool::iw3::SND_CHANNEL_AMBIENT: return zonetool::iw4::SND_CHANNEL_AMBIENT;
				case zonetool::iw3::SND_CHANNEL_HURT: return zonetool::iw4::SND_CHANNEL_HURT;
				case zonetool::iw3::SND_CHANNEL_PLAYER1: return zonetool::iw4::SND_CHANNEL_PLAYER1;
				case zonetool::iw3::SND_CHANNEL_PLAYER2: return zonetool::iw4::SND_CHANNEL_PLAYER2;
				case zonetool::iw3::SND_CHANNEL_MUSIC: return zonetool::iw4::SND_CHANNEL_MUSIC;
				case zonetool::iw3::SND_CHANNEL_MUSICNOPAUSE: return zonetool::iw4::SND_CHANNEL_MUSICNOPAUSE;
				case zonetool::iw3::SND_CHANNEL_MISSION: return zonetool::iw4::SND_CHANNEL_MISSION;
				case zonetool::iw3::SND_CHANNEL_ANNOUNCER: return zonetool::iw4::SND_CHANNEL_ANNOUNCER;
				case zonetool::iw3::SND_CHANNEL_SHELLSHOCK: return zonetool::iw4::SND_CHANNEL_SHELLSHOCK;
				default:
					ZONETOOL_WARNING("sound \"%s\" has unknown IW3 channel %u", alias_name, channel);
					return zonetool::iw4::SND_CHANNEL_AUTO;
				}
			}

			bool is_master(const int flags)
			{
				zonetool::iw3::SoundAliasFlags source{};
				source.intValue = static_cast<unsigned int>(flags);
				return source.isMaster;
			}

			int convert_flags(const int flags, const char* alias_name)
			{
				zonetool::iw3::SoundAliasFlags source{};
				source.intValue = static_cast<unsigned int>(flags);

				zonetool::iw4::SoundAliasFlags target{};
				target.looping = source.looping;
				target.isMaster = source.isMaster;
				target.isSlave = source.isSlave;
				target.fullDryLevel = source.fullDryLevel;
				target.noWetLevel = source.noWetLevel;
				target.randomLooping = source.randomLooping;
				target.type = source.type;
				target.channel = convert_channel(source.channel, alias_name);
				return static_cast<int>(target.intValue);
			}

			zonetool::iw4::SpeakerMap* convert_speaker_map(zonetool::iw3::SpeakerMap* asset, x86::allocator& allocator)
			{
				const auto new_asset = allocator.allocate<zonetool::iw4::SpeakerMap>();
				COPY_VALUE(isDefault);
				COPY_POINTER_RAW(name);

				for (auto x = 0; x < 2; x++)
				{
					for (auto y = 0; y < 2; y++)
					{
						const auto& source = asset->channelMaps[x][y];
						auto& target = new_asset->channelMaps[x][y];
						target.entryCount = source.speakerCount;
						for (auto i = 0; i < 6; i++)
						{
							target.speakers[i].speaker = source.speakers[i].speaker;
							target.speakers[i].numLevels = source.speakers[i].numLevels;
							target.speakers[i].levels[0] = source.speakers[i].levels[0];
							target.speakers[i].levels[1] = source.speakers[i].levels[1];
						}
					}
				}

				return new_asset;
			}

			zonetool::iw4::SoundFile* convert_sound_file(zonetool::iw3::SoundFile* asset, const char* alias_name, x86::allocator& allocator)
			{
				const auto new_asset = allocator.allocate<zonetool::iw4::SoundFile>();
				new_asset->exists = asset->exists;

				switch (asset->type)
				{
				case zonetool::iw3::SAT_LOADED:
					new_asset->type = static_cast<char>(zonetool::iw4::SAT_LOADED);
					new_asset->sound.loadSnd = asset->u.loadSnd ? loadedsound::convert(asset->u.loadSnd.get(), allocator) : nullptr;
					break;
				case zonetool::iw3::SAT_STREAMED:
					new_asset->type = static_cast<char>(zonetool::iw4::SAT_STREAMED);
					new_asset->sound.streamSnd.dir.value = asset->u.streamSnd.dir.value;
					new_asset->sound.streamSnd.name.value = asset->u.streamSnd.name.value;
					break;
				default:
					ZONETOOL_WARNING("sound \"%s\" has IW3 sound file type %d, it is not converted", alias_name, asset->type);
					return nullptr;
				}

				return new_asset;
			}

			void convert_alias(zonetool::iw3::snd_alias_t* asset, zonetool::iw4::snd_alias_t* new_asset, x86::allocator& allocator)
			{
				COPY_POINTER_RAW(aliasName);
				COPY_POINTER_RAW(subtitle);
				COPY_POINTER_RAW(secondaryAliasName);
				COPY_POINTER_RAW(chainAliasName);
				new_asset->soundFile = asset->soundFile ? convert_sound_file(asset->soundFile.get(), asset->aliasName.get(), allocator) : nullptr;
				COPY_VALUE(sequence);
				COPY_VALUE(volMin);
				COPY_VALUE(volMax);
				COPY_VALUE(pitchMin);
				COPY_VALUE(pitchMax);
				COPY_VALUE(distMin);
				COPY_VALUE(distMax);
				new_asset->flags = convert_flags(asset->flags, asset->aliasName.get());
				new_asset->___u15.slavePercentage = is_master(asset->flags) ? 0.0f : asset->slavePercentage; // unused on a master (0x5BC2B0)
				COPY_VALUE(probability);
				COPY_VALUE(lfePercentage);
				COPY_VALUE(centerPercentage);
				COPY_VALUE(startDelay);
				new_asset->volumeFalloffCurve = asset->volumeFalloffCurve ? soundcurve::convert(asset->volumeFalloffCurve.get(), allocator) : nullptr;
				COPY_VALUE(envelopMin);
				COPY_VALUE(envelopMax);
				COPY_VALUE(envelopPercentage);
				new_asset->speakerMap = asset->speakerMap ? convert_speaker_map(asset->speakerMap.get(), allocator) : nullptr;
			}
		}

		zonetool::iw4::snd_alias_list_t* convert(zonetool::iw3::snd_alias_list_t* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::snd_alias_list_t>();
			COPY_POINTER_RAW(aliasName);
			COPY_VALUE(count);

			const auto head = allocator.allocate<zonetool::iw4::snd_alias_t>(asset->count);
			for (auto i = 0; i < asset->count; i++)
			{
				convert_alias(&asset->head.get()[i], &head[i], allocator);
			}

			new_asset->head = head;
			return new_asset;
		}
	}
}
