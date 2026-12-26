#include <std_include.hpp>
#include "../include.hpp"
#include "loadedsound.hpp"

#include <mmreg.h>

#include <iw6/assets/loadedsound.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace loadedsound
	{
		namespace
		{
			constexpr std::array<std::int32_t, 89> adpcm_step_sizes =
			{
				7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
				130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
				1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132,
				7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
			};

			constexpr std::array<std::int32_t, 8> adpcm_index_steps = {-1, -1, -1, -1, 2, 4, 6, 8};

			std::string get_name(const LoadedSound* asset)
			{
				const std::string name = asset->name.get();
				return name.substr(0, name.find_last_of('.'));
			}

			std::int16_t decode_adpcm_sample(const std::uint32_t code, std::int32_t& sample, std::int32_t& step_index)
			{
				const auto step = adpcm_step_sizes[step_index];
				auto difference = step >> 3;
				difference += code & 1 ? step >> 2 : 0;
				difference += code & 2 ? step >> 1 : 0;
				difference += code & 4 ? step : 0;

				sample = std::clamp(code & 8 ? sample - difference : sample + difference, -32768, 32767);
				step_index = std::clamp(step_index + adpcm_index_steps[code & 7], 0, 88);
				return static_cast<std::int16_t>(sample);
			}

			void decode_adpcm_block(const std::span<const std::uint8_t> block, const std::uint32_t channel_count, std::vector<std::int16_t>& samples)
			{
				const auto header_size = 4 * channel_count;
				const auto group_count = (block.size() - header_size) / header_size;
				const auto first_sample = samples.size();
				samples.resize(first_sample + (group_count * 8 + 1) * channel_count);

				for (auto channel = 0u; channel < channel_count; channel++)
				{
					const auto header = &block[channel * 4];
					std::int32_t sample = static_cast<std::int16_t>(header[0] | header[1] << 8);
					std::int32_t step_index = std::min<std::int32_t>(header[2], 88);

					auto target = &samples[first_sample + channel];
					*target = static_cast<std::int16_t>(sample);
					for (std::size_t group = 0; group < group_count; group++)
					{
						const auto codes = &block[header_size * (group + 1) + channel * 4];
						for (auto i = 0; i < 8; i++)
						{
							target += channel_count;
							*target = decode_adpcm_sample(codes[i / 2] >> (i % 2 * 4) & 0xF, sample, step_index);
						}
					}
				}
			}

			std::vector<std::int16_t> decode_adpcm(const std::span<const std::uint8_t> data, const std::uint32_t channel_count, const std::uint32_t block_size)
			{
				std::vector<std::int16_t> samples;
				for (std::size_t offset = 0; offset < data.size(); offset += block_size)
				{
					const auto block = data.subspan(offset, std::min<std::size_t>(block_size, data.size() - offset));
					if (block.size() > 4 * channel_count)
					{
						decode_adpcm_block(block, channel_count, samples);
					}
				}
				return samples;
			}

			void set_data(const void* data, const std::size_t size, zonetool::iw6::XA2Sound& sound, utils::memory::allocator& allocator)
			{
				sound.data = allocator.allocate_array<char>(size);
				std::memcpy(sound.data, data, size);
				sound.loadedSize = static_cast<unsigned int>(size);
			}

			bool convert_data(const LoadedSound* asset, zonetool::iw6::XA2Sound& sound, utils::memory::allocator& allocator)
			{
				const auto& info = asset->sound.info;
				const auto data = asset->sound.data.get();
				if (!data || !info.rate || info.channels <= 0)
				{
					return false;
				}

				switch (info.format)
				{
				case WAVE_FORMAT_PCM:
					sound.format.numBits = static_cast<unsigned short>(info.bits);
					set_data(data, info.data_len, sound, allocator);
					return true;
				case WAVE_FORMAT_DVI_ADPCM:
				{
					if (info.bits != 4 || info.block_size <= 4u * info.channels)
					{
						return false;
					}

					const std::span bytes(reinterpret_cast<const std::uint8_t*>(data), info.data_len);
					const auto samples = decode_adpcm(bytes, info.channels, info.block_size);
					sound.format.numBits = 16;
					set_data(samples.data(), samples.size() * sizeof(std::int16_t), sound, allocator);
					return true;
				}
				default:
					return false;
				}
			}
		}

		zonetool::iw6::LoadedSound* convert(LoadedSound* asset, utils::memory::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw6::LoadedSound>();
			new_asset->name = allocator.duplicate_string(get_name(asset));

			auto& sound = new_asset->sound;
			const auto& info = asset->sound.info;
			if (!convert_data(asset, sound, allocator))
			{
				ZONETOOL_WARNING("Loaded sound \"%s\" is not converted (format %d, %d bits, %u Hz)", asset->name.get(), info.format, info.bits, info.rate);
				return nullptr;
			}

			auto& format = sound.format;
			format.format = zonetool::iw6::SND_FORMAT_PCM;
			format.sampleRate = info.rate;
			format.channels = static_cast<unsigned short>(info.channels);
			format.blockAlign = static_cast<unsigned short>(format.channels * format.numBits / 8);
			format.avgBytesPerSec = format.sampleRate * format.blockAlign;
			format.dataByteCount = sound.loadedSize;
			format.numSamples = sound.loadedSize / format.blockAlign;

			return new_asset;
		}

		void dump(LoadedSound* asset)
		{
			utils::memory::allocator allocator;
			if (const auto converted_asset = convert(asset, allocator))
			{
				zonetool::iw6::loaded_sound::dump(converted_asset);
			}
		}
	}
}
