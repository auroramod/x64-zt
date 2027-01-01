#include <std_include.hpp>

#include "../include.hpp"
#include "sound.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace sound
	{
		namespace
		{
			zonetool::iw5::SoundChannel convert_channel(const unsigned int channel, const char* alias_name)
			{
				switch (channel)
				{
				case zonetool::iw4::SND_CHANNEL_PHYSICS: return zonetool::iw5::SND_CHANNEL_PHYSICS;
				case zonetool::iw4::SND_CHANNEL_AMBDIST1: return zonetool::iw5::SND_CHANNEL_AMBDIST1;
				case zonetool::iw4::SND_CHANNEL_AMBDIST2: return zonetool::iw5::SND_CHANNEL_AMBDIST2;
				case zonetool::iw4::SND_CHANNEL_AUTO: return zonetool::iw5::SND_CHANNEL_AUTO;
				case zonetool::iw4::SND_CHANNEL_AUTO2: return zonetool::iw5::SND_CHANNEL_AUTO2;
				case zonetool::iw4::SND_CHANNEL_AUTODOG: return zonetool::iw5::SND_CHANNEL_AUTODOG;
				case zonetool::iw4::SND_CHANNEL_BULLETIMPACT: return zonetool::iw5::SND_CHANNEL_BULLETIMPACT;
				case zonetool::iw4::SND_CHANNEL_BULLETWHIZBY: return zonetool::iw5::SND_CHANNEL_BULLETWHIZBY;
				case zonetool::iw4::SND_CHANNEL_EXPLOSIVEIMPACT: return zonetool::iw5::SND_CHANNEL_EXPLOSIVEIMPACT;
				case zonetool::iw4::SND_CHANNEL_ELEMENT: return zonetool::iw5::SND_CHANNEL_ELEMENT;
				case zonetool::iw4::SND_CHANNEL_AUTO2D: return zonetool::iw5::SND_CHANNEL_AUTO2D;
				case zonetool::iw4::SND_CHANNEL_VEHICLE: return zonetool::iw5::SND_CHANNEL_VEHICLE;
				case zonetool::iw4::SND_CHANNEL_VEHICLELIMITED: return zonetool::iw5::SND_CHANNEL_VEHICLELIMITED;
				case zonetool::iw4::SND_CHANNEL_MENU: return zonetool::iw5::SND_CHANNEL_MENU;
				case zonetool::iw4::SND_CHANNEL_BODY: return zonetool::iw5::SND_CHANNEL_BODY;
				case zonetool::iw4::SND_CHANNEL_BODY2D: return zonetool::iw5::SND_CHANNEL_BODY2D;
				case zonetool::iw4::SND_CHANNEL_RELOAD: return zonetool::iw5::SND_CHANNEL_RELOAD;
				case zonetool::iw4::SND_CHANNEL_RELOAD2D: return zonetool::iw5::SND_CHANNEL_RELOAD2D;
				case zonetool::iw4::SND_CHANNEL_ITEM: return zonetool::iw5::SND_CHANNEL_ITEM;
				case zonetool::iw4::SND_CHANNEL_EFFECTS1: return zonetool::iw5::SND_CHANNEL_EFFECTS1;
				case zonetool::iw4::SND_CHANNEL_EFFECTS2: return zonetool::iw5::SND_CHANNEL_EFFECTS2;
				case zonetool::iw4::SND_CHANNEL_WEAPON: return zonetool::iw5::SND_CHANNEL_WEAPON;
				case zonetool::iw4::SND_CHANNEL_WEAPON2D: return zonetool::iw5::SND_CHANNEL_WEAPON2D;
				case zonetool::iw4::SND_CHANNEL_NONSHOCK: return zonetool::iw5::SND_CHANNEL_NONSHOCK;
				case zonetool::iw4::SND_CHANNEL_VOICE: return zonetool::iw5::SND_CHANNEL_VOICE;
				case zonetool::iw4::SND_CHANNEL_LOCAL: return zonetool::iw5::SND_CHANNEL_LOCAL;
				case zonetool::iw4::SND_CHANNEL_LOCAL2: return zonetool::iw5::SND_CHANNEL_LOCAL2;
				case zonetool::iw4::SND_CHANNEL_LOCAL3: return zonetool::iw5::SND_CHANNEL_LOCAL3;
				case zonetool::iw4::SND_CHANNEL_AMBIENT: return zonetool::iw5::SND_CHANNEL_AMBIENT;
				case zonetool::iw4::SND_CHANNEL_HURT: return zonetool::iw5::SND_CHANNEL_HURT;
				case zonetool::iw4::SND_CHANNEL_PLAYER1: return zonetool::iw5::SND_CHANNEL_PLAYER1;
				case zonetool::iw4::SND_CHANNEL_PLAYER2: return zonetool::iw5::SND_CHANNEL_PLAYER2;
				case zonetool::iw4::SND_CHANNEL_MUSIC: return zonetool::iw5::SND_CHANNEL_MUSIC;
				case zonetool::iw4::SND_CHANNEL_MUSICNOPAUSE: return zonetool::iw5::SND_CHANNEL_MUSICNOPAUSE;
				case zonetool::iw4::SND_CHANNEL_MISSION: return zonetool::iw5::SND_CHANNEL_MISSION;
				case zonetool::iw4::SND_CHANNEL_ANNOUNCER: return zonetool::iw5::SND_CHANNEL_ANNOUNCER;
				case zonetool::iw4::SND_CHANNEL_SHELLSHOCK: return zonetool::iw5::SND_CHANNEL_SHELLSHOCK;
				default:
					ZONETOOL_WARNING("sound \"%s\" has unknown IW4 channel %u", alias_name, channel);
					return zonetool::iw5::SND_CHANNEL_AUTO;
				}
			}

			zonetool::iw5::SpeakerMap* convert_speaker_map(zonetool::iw4::SpeakerMap* asset, x86::allocator& allocator)
			{
				const auto new_asset = allocator.allocate<zonetool::iw5::SpeakerMap>();
				COPY_VALUE(isDefault);
				COPY_POINTER_RAW(name);

				for (auto x = 0; x < 2; x++)
				{
					for (auto y = 0; y < 2; y++)
					{
						const auto& source = asset->channelMaps[x][y];
						auto& target = new_asset->channelMaps[x][y];
						target.speakerCount = source.entryCount;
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

			zonetool::iw5::SoundFile* convert_sound_file(zonetool::iw4::SoundFile* asset, const char* alias_name, x86::allocator& allocator)
			{
				const auto new_asset = allocator.allocate<zonetool::iw5::SoundFile>();
				new_asset->exists = asset->exists;

				switch (asset->type)
				{
				case zonetool::iw4::SAT_LOADED:
					if (!asset->sound.loadSnd)
					{
						return nullptr;
					}

					new_asset->type = static_cast<unsigned char>(zonetool::iw5::SAT_LOADED);
					new_asset->u.loadSnd = convert(asset->sound.loadSnd.get(), allocator);
					break;
				case zonetool::iw4::SAT_STREAMED:
					new_asset->type = static_cast<unsigned char>(zonetool::iw5::SAT_STREAMED);
					new_asset->u.streamSnd.dir.value = asset->sound.streamSnd.dir.value;
					new_asset->u.streamSnd.name.value = asset->sound.streamSnd.name.value;
					break;
				default:
					ZONETOOL_WARNING("sound \"%s\" has IW4 sound file type %d, it is not converted", alias_name, asset->type);
					return nullptr;
				}

				return new_asset;
			}

			bool convert_alias(zonetool::iw4::snd_alias_t* asset, zonetool::iw5::snd_alias_t* new_asset, x86::allocator& allocator)
			{
				const auto alias_name = asset->aliasName.get();
				if (!asset->soundFile)
				{
					return false;
				}

				new_asset->soundFile = convert_sound_file(asset->soundFile.get(), alias_name, allocator);
				if (!new_asset->soundFile)
				{
					return false;
				}

				COPY_POINTER_RAW(aliasName);
				COPY_POINTER_RAW(subtitle);
				COPY_POINTER_RAW(secondaryAliasName);
				COPY_POINTER_RAW(chainAliasName);
				COPY_POINTER_RAW(mixerGroup);
				COPY_VALUE(sequence);
				COPY_VALUE(volMin);
				COPY_VALUE(volMax);
				new_asset->volModIndex = zonetool::iw5::SND_VOLMOD_DEFAULT;
				COPY_VALUE(pitchMin);
				COPY_VALUE(pitchMax);
				COPY_VALUE(distMin);
				COPY_VALUE(distMax);
				COPY_VALUE(velocityMin);

				new_asset->flags.intValue = static_cast<unsigned int>(asset->flags);
				new_asset->flags.channel = convert_channel(new_asset->flags.channel, alias_name);
				new_asset->masterPriority = 50;
				new_asset->slavePercentage = 1.0f;
				if (new_asset->flags.isMaster)
				{
					new_asset->masterPriority = 75;
					new_asset->masterPercentage = asset->___u15.masterPercentage;
				}
				else if (new_asset->flags.isSlave)
				{
					new_asset->slavePercentage = asset->___u15.slavePercentage;
				}

				COPY_VALUE(probability);
				COPY_VALUE(lfePercentage);
				COPY_VALUE(centerPercentage);
				COPY_VALUE(startDelay);
				new_asset->volumeFalloffCurve = asset->volumeFalloffCurve ? convert(asset->volumeFalloffCurve.get(), allocator) : nullptr;
				COPY_VALUE(envelopMin);
				COPY_VALUE(envelopMax);
				COPY_VALUE(envelopPercentage);
				new_asset->speakerMap = asset->speakerMap ? convert_speaker_map(asset->speakerMap.get(), allocator) : nullptr;
				return true;
			}
		}

		zonetool::iw5::LoadedSound* convert(zonetool::iw4::LoadedSound* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::LoadedSound>();
			COPY_POINTER_RAW(name);
			new_asset->sound.info.format = asset->sound.info.format;
			new_asset->sound.info.data_ptr.value = asset->sound.info.data_ptr.value;
			new_asset->sound.info.data_len = asset->sound.info.data_len;
			new_asset->sound.info.rate = asset->sound.info.rate;
			new_asset->sound.info.bits = asset->sound.info.bits;
			new_asset->sound.info.channels = asset->sound.info.channels;
			new_asset->sound.info.samples = asset->sound.info.samples;
			new_asset->sound.info.block_size = asset->sound.info.block_size;
			new_asset->sound.info.initial_ptr.value = asset->sound.info.initial_ptr.value;
			new_asset->sound.data.value = asset->sound.data.value;
			return new_asset;
		}

		zonetool::iw5::SndCurve* convert(zonetool::iw4::SndCurve* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::SndCurve>();
			COPY_POINTER_RAW(filename);
			COPY_VALUE(knotCount);
			COPY_ARR(knots);
			return new_asset;
		}

		zonetool::iw5::snd_alias_list_t* convert(zonetool::iw4::snd_alias_list_t* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::snd_alias_list_t>();
			COPY_POINTER_RAW(aliasName);

			const auto head = allocator.allocate<zonetool::iw5::snd_alias_t>(asset->count);
			auto count = 0;
			for (auto i = 0; i < asset->count; i++)
			{
				if (convert_alias(&asset->head.get()[i], &head[count], allocator))
				{
					count++;
				}
			}

			new_asset->head = head;
			new_asset->count = count;
			return new_asset;
		}
	}
}
