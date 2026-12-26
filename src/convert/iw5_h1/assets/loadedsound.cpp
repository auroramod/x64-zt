#include <std_include.hpp>
#include "../include.hpp"
#include "loadedsound.hpp"

#include <formats/audio/audio.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace loadedsound
	{
		void dump(LoadedSound* asset)
		{
			const std::string name = asset->name.get();
			const auto& info = asset->sound.info;
			if (!asset->sound.data || info.format != 1)
			{
				ZONETOOL_WARNING("LoadedSound \"%s\" has format %d, only PCM is converted", name.data(), info.format);
				return;
			}

			const audio::pcm_format format
			{
				.channel_count = static_cast<std::uint16_t>(info.channels),
				.sample_rate = info.rate,
				.block_align = static_cast<std::uint16_t>(info.channels * info.bits / 8),
				.bits_per_sample = static_cast<std::uint16_t>(info.bits),
			};

			const auto wav = audio::write_wav(format, std::string_view(asset->sound.data.get(), info.data_len));

			const auto extension = name.find_last_of('.');
			auto file = filesystem::file("loaded_sound/" + name.substr(0, extension) + ".wav");
			file.open("wb");
			file.write(wav.data(), wav.size(), 1);
			file.close();
		}
	}
}
