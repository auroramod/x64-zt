#include <std_include.hpp>

#include "sound.hpp"

#include "../../iw6_h1/converter.hpp"

#include <formats/audio/flac.hpp>
#include <iw6/assets/sound.hpp>
#include <iw7/common/sound_builder.hpp>
#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::sound
{
	namespace
	{
		namespace target = zonetool::iw7;
		namespace builder = target::sound_builder;

		std::optional<target::SndChannel> convert_channel(const SoundChannel channel)
		{
			switch (channel)
			{
			case SND_CHANNEL_PHYSICS:
				return target::SND_CHANNEL_PHYSICS_LO_UNRES_3D_LIM;
			case SND_CHANNEL_ELEMENT:
				return target::SND_CHANNEL_AMB_ELM_UNRES_3D;
			case SND_CHANNEL_ELEMENT_INT:
				return target::SND_CHANNEL_AMB_ELM_INT_UNRES_3D;
			case SND_CHANNEL_ELEMENT_EXT:
				return target::SND_CHANNEL_AMB_ELM_EXT_UNRES_3D;
			case SND_CHANNEL_ELEMENT2D:
				return target::SND_CHANNEL_AMB_ELM_UNRES_2D;
			case SND_CHANNEL_AMBIENT:
				return target::SND_CHANNEL_AMB_BED_2D;
			case SND_CHANNEL_AUTO:
			case SND_CHANNEL_AUTO2:
				return target::SND_CHANNEL_SPECIAL_LO_UNRES_1_3D;
			case SND_CHANNEL_AUTO2D:
				return target::SND_CHANNEL_SPECIAL_LO_UNRES_1_2D;
			case SND_CHANNEL_NORESTRICT:
				return target::SND_CHANNEL_SPECIAL_HI_UNRES_1_3D;
			case SND_CHANNEL_NORESTRICT2D:
				return target::SND_CHANNEL_SPECIAL_HI_UNRES_1_2D;
			case SND_CHANNEL_EFFECTS1:
				return target::SND_CHANNEL_SCN_FX_RES_3D;
			case SND_CHANNEL_EFFECTS2:
			case SND_CHANNEL_EFFECTS3:
				return target::SND_CHANNEL_SCN_FX_UNRES_3D;
			case SND_CHANNEL_EFFECTS2D1:
			case SND_CHANNEL_EFFECTS2D2:
				return target::SND_CHANNEL_SCN_FX_UNRES_2D;
			case SND_CHANNEL_EXPLOSION1:
				return target::SND_CHANNEL_EXPLO_1_3D;
			case SND_CHANNEL_EXPLOSION2:
				return target::SND_CHANNEL_EXPLO_2_3D;
			case SND_CHANNEL_EXPLOSION3:
				return target::SND_CHANNEL_EXPLO_3_3D;
			case SND_CHANNEL_EXPLOSION4:
				return target::SND_CHANNEL_EXPLO_4_3D;
			case SND_CHANNEL_EXPLOSION5:
				return target::SND_CHANNEL_EXPLO_5_3D;
			case SND_CHANNEL_EXPLOSIONDIST1:
				return target::SND_CHANNEL_EXPLO_DIST_1_3D;
			case SND_CHANNEL_EXPLOSIONDIST2:
				return target::SND_CHANNEL_EXPLO_DIST_2_3D;
			case SND_CHANNEL_MUSIC_EMITTER:
				return target::SND_CHANNEL_MUS_EMITTER_3D;
			case SND_CHANNEL_VEHICLE:
				return target::SND_CHANNEL_VEHICLE_HI_UNRES_3D;
			default:
				return {};
			}
		}

		template <std::size_t Size>
		unsigned char find_curve(const SndCurve* curve, const std::string(&curves)[Size], const char* alias)
		{
			const auto is_default = !curve || curve->isDefault || !curve->name || *curve->name == '$';
			const auto index = builder::find_index(is_default ? "default" : curve->name, curves);
			if (!index)
			{
				ZONETOOL_WARNING("Sound alias \"%s\": IW7 has no curve \"%s\"", alias, curve->name);
			}

			return static_cast<unsigned char>(index.value_or(*builder::find_index("default", curves)));
		}

		float get_volume_scale(const std::string& group)
		{
			const auto* asset = db_find_x_asset_header_safe(ASSET_TYPE_RAWFILE, "soundaliases/volumemodgroups.svmod").rawfile;
			if (!asset)
			{
				return 1.0f;
			}

			std::istringstream stream(h1::rawfile::read_rawfile(asset));
			for (std::string line; std::getline(stream, line);)
			{
				const auto columns = utils::string::split(line, ',');
				if (columns.size() > 1 && columns[0] == group)
				{
					return std::strtof(columns[1].data(), nullptr) * 1.042f; // stock IW7 volume ratio
				}
			}

			return 1.0f;
		}

		std::optional<std::string> read_loaded_sound(const LoadedSound* asset)
		{
			const auto& sound = asset->sound;
			const std::string data(sound.data, sound.loadedSize);
			if (audio::is_flac(data))
			{
				return data;
			}

			if (sound.format.format != SND_FORMAT_PCM)
			{
				return {};
			}

			return flac::encode(
			{
				.format =
				{
					.channel_count = sound.format.channels,
					.sample_rate = sound.format.sampleRate,
					.block_align = sound.format.blockAlign,
					.bits_per_sample = sound.format.numBits,
				},
				.samples = data,
			});
		}

		std::string get_file_name(const snd_alias_t& alias, const int index)
		{
			const auto& file = *alias.soundFile;
			const auto* loaded = file.type == SAT_LOADED ? file.u.loadSnd : file.type == SAT_PRIMED ? file.u.primedSnd.loadedPart : nullptr;
			if (!loaded)
			{
				return std::format("streamed/{}_{}", alias.aliasName, index);
			}

			auto name = utils::string::to_lower(loaded->name);
			std::ranges::replace(name, '\\', '/');
			return name.substr(0, name.find_last_of('.'));
		}

		std::optional<target::SndAlias> convert_alias(const snd_alias_t& alias, const int index, utils::memory::allocator& allocator)
		{
			if (!alias.soundFile || !alias.soundFile->exists)
			{
				ZONETOOL_WARNING("Sound alias \"%s\" has no sound file", alias.aliasName);
				return {};
			}

			const auto& file = *alias.soundFile;
			const auto is_loaded = file.type == SAT_LOADED;
			const auto data = is_loaded ? read_loaded_sound(file.u.loadSnd) : zonetool::iw6::sound::read_stream_file(file.u.streamSnd.filename);
			const auto info = data ? audio::read_flac_stream_info(*data) : std::nullopt;
			if (!info)
			{
				ZONETOOL_WARNING("Sound alias \"%s\": the sound file \"%s\" is not converted", alias.aliasName, get_file_name(alias, index).data());
				return {};
			}

			const auto name = get_file_name(alias, index);
			builder::dump_flac(name, *data);

			SoundAliasFlags flags{};
			flags.intValue = alias.flags;
			const auto is_3d = h1::sound::is_3d_channel(flags.packed.channel);
			const auto channel = convert_channel(flags.packed.channel);
			if (!channel)
			{
				ZONETOOL_WARNING("Sound alias \"%s\": sound channel %u has no IW7 mapping", alias.aliasName, flags.packed.channel);
			}

			const std::string group = zonetool::iw6::get_vol_mod_name(alias.volModIndex);
			const auto volume_scale = get_volume_scale(group);

			auto new_alias = builder::make_alias(alias.aliasName);
			new_alias.subtitle = alias.subtitle;
			new_alias.secondaryAliasName = alias.secondaryAliasName;
			new_alias.assetFileName = allocator.duplicate_string(name);
			new_alias.volMin = std::min(alias.volMin * volume_scale, 1.0f);
			new_alias.volMax = std::min(alias.volMax * volume_scale, 1.0f);
			new_alias.volModIndex = builder::find_index(group, target::VOLMODS).value_or(*builder::find_index("default", target::VOLMODS));
			new_alias.pitchMin = alias.pitchMin;
			new_alias.pitchMax = alias.pitchMax;
			new_alias.donutFadeEnd = alias.distMin;
			new_alias.distMin = alias.distMin;
			new_alias.distMax = alias.distMax;
			new_alias.velocityMin = alias.velocityMin;
			new_alias.masterPriority = alias.masterPriority;
			new_alias.masterPercentage = alias.masterPercentage;
			new_alias.slavePercentage = alias.slavePercentage;
			new_alias.probability = alias.probability;
			new_alias.lfePercentage = alias.lfePercentage;
			new_alias.centerPercentage = alias.centerPercentage;
			new_alias.startDelay = alias.startDelay;
			new_alias.volumeFalloffCurveIndex = find_curve(alias.volumeFalloffCurve, target::vf_curves_s, alias.aliasName);
			new_alias.lpfCurveIndex = find_curve(alias.lpfCurve, target::lpf_curves_s, alias.aliasName);
			new_alias.reverbSendCurveIndex = find_curve(alias.reverbSendCurve, target::rvb_curves_s, alias.aliasName);
			new_alias.envelopMin = alias.envelopMin;
			new_alias.envelopMax = alias.envelopMax;
			new_alias.envelopPercentage = alias.envelopPercentage;
			new_alias.reverbMultiplier = flags.packed.noWetLevel ? alias.wetMixOverride : 1.0f;
			if (alias.speakerMap && !alias.speakerMap->isDefault)
			{
				const auto map = builder::find_index(alias.speakerMap->name, target::speaker_maps_s);
				new_alias.speakerMapIndex = static_cast<unsigned char>(map.value_or(new_alias.speakerMapIndex));
			}

			if (is_3d && info->channel_count == 2) // stock IW7 emitters
			{
				new_alias.stereoSpreadMinDist = 35.0f;
				new_alias.stereoSpreadMaxDist = 250.0f;
			}

			new_alias.flags.looping = !flags.packed.looping ? 0 : flags.packed.randomLooping ? 3 : 1;
			new_alias.flags.reverb = flags.packed.fullDryLevel;
			new_alias.flags.type = is_loaded ? target::SAT_LOADED : target::SAT_STREAMED;
			new_alias.flags.channel = channel.value_or(is_3d ? target::SND_CHANNEL_SPECIAL_LO_UNRES_1_3D : target::SND_CHANNEL_SPECIAL_LO_UNRES_1_2D);
			return new_alias;
		}
	}

	target::SndAliasList* convert(const std::string& name, utils::memory::allocator& allocator)
	{
		const auto* list = db_find_x_asset_header_safe(ASSET_TYPE_SOUND, name).sound;
		if (!list || !list->head)
		{
			return nullptr;
		}

		std::vector<target::SndAlias> aliases;
		for (auto i = 0; i < list->count; i++)
		{
			if (const auto alias = convert_alias(list->head[i], i, allocator))
			{
				aliases.push_back(*alias);
			}
		}

		auto* new_list = allocator.allocate<target::SndAliasList>();
		new_list->aliasName = list->aliasName;
		new_list->count = static_cast<int>(aliases.size());
		new_list->head = allocator.allocate_array<target::SndAlias>(aliases.size());
		std::ranges::copy(aliases, new_list->head);
		return new_list;
	}
}
