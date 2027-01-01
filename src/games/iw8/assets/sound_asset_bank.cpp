#include <std_include.hpp>
#include "sound_asset_bank.hpp"
#include "streamkey.hpp"

#include <io/game_files.hpp>
#include <utils/flags.hpp>

#include <opus.h>
#include <FLAC/stream_encoder.h>

namespace zonetool::iw8::sound_asset_bank
{
	namespace
	{
		struct flac_audio
		{
			std::string frames;
			std::vector<std::size_t> frame_offsets;
		};

		struct streamed_audio
		{
			unsigned int id;
			std::string_view source;
			flac_audio audio;
		};

		struct streamed_bank
		{
			std::string data;
			std::vector<streamed_audio> audio;
		};

		struct converted_entry
		{
			SndAssetBankEntry entry;
			std::string payload;
		};

		using stream_index = std::unordered_multimap<unsigned int, const streamed_audio*>;

		const SndAssetBankHeader* get_header(const std::string_view data)
		{
			if (data.size() < sizeof(SndAssetBankHeader) || std::memcmp(data.data(), "2UX#", 4))
			{
				return nullptr;
			}

			const auto* header = reinterpret_cast<const SndAssetBankHeader*>(data.data());
			const auto entries_end = header->entryOffset + static_cast<std::uint64_t>(header->entryCount) * sizeof(SndAssetBankEntry);
			if (header->entrySize != sizeof(SndAssetBankEntry) || entries_end > data.size() || header->checksumOffset > data.size())
			{
				return nullptr;
			}

			return header;
		}

		std::span<const SndAssetBankEntry> get_entries(const std::string_view data)
		{
			const auto* header = get_header(data);
			if (!header)
			{
				return {};
			}

			return {reinterpret_cast<const SndAssetBankEntry*>(data.data() + header->entryOffset), header->entryCount};
		}

		std::string_view get_bytes(const std::string_view data, const std::uint64_t offset, const std::uint64_t size)
		{
			if (offset > data.size() || size > data.size() - offset)
			{
				throw std::runtime_error(std::format("entry data 0x{:X}+0x{:X} is out of the bank", offset, size));
			}

			return data.substr(offset, size);
		}

		std::string_view get_opus_packets(const std::string_view data, const SndAssetBankEntry& entry)
		{
			return get_bytes(data, entry.offset + entry.seekTableSize, entry.size);
		}

		std::string_view get_entry_bytes(const std::string_view data, const SndAssetBankEntry& entry)
		{
			return get_bytes(data, entry.offset, static_cast<std::uint64_t>(entry.seekTableSize) + entry.size + entry.hybridPcmSize);
		}

		std::vector<FLAC__int32> decode_opus(const std::string_view packets, const SndAssetBankEntry& entry)
		{
			const auto channels = static_cast<int>(entry.channelCount);
			auto error = OPUS_OK;
			const std::unique_ptr<OpusDecoder, decltype(&opus_decoder_destroy)> decoder(
				opus_decoder_create(entry.frameRate, channels, &error), opus_decoder_destroy);
			if (error != OPUS_OK)
			{
				throw std::runtime_error(std::format("opus decoder for {} Hz, {} channels: {}", entry.frameRate, channels, opus_strerror(error)));
			}

			std::vector<opus_int16> pcm;
			std::vector<opus_int16> frame(5760 * channels);
			std::size_t position = 0;
			while (position + 2 <= packets.size())
			{
				std::uint16_t length{};
				std::memcpy(&length, packets.data() + position, sizeof(length));
				position += sizeof(length);
				if (!length)
				{
					break;
				}

				if (position + length > packets.size())
				{
					throw std::runtime_error(std::format("opus packet at 0x{:X} is truncated", position));
				}

				const auto samples = opus_decode(decoder.get(), reinterpret_cast<const unsigned char*>(packets.data() + position),
					length, frame.data(), 5760, 0);
				if (samples < 0)
				{
					throw std::runtime_error(std::format("opus packet at 0x{:X}: {}", position, opus_strerror(samples)));
				}

				pcm.insert(pcm.end(), frame.begin(), frame.begin() + samples * channels);
				position += length;
			}

			if (position != packets.size())
			{
				throw std::runtime_error(std::format("opus data has 0x{:X} bytes after the last packet", packets.size() - position));
			}

			const std::size_t frame_count = entry.frameCount;
			const auto total = pcm.size() / channels;
			const auto skip = total >= 960 + frame_count ? 960 : total - std::min(total, frame_count);
			const auto copied = std::min(frame_count, total - skip) * channels;

			std::vector<FLAC__int32> samples(frame_count * channels);
			std::copy_n(pcm.begin() + skip * channels, copied, samples.begin());
			return samples;
		}

		FLAC__StreamEncoderWriteStatus write_flac(const FLAC__StreamEncoder*, const FLAC__byte buffer[], const std::size_t bytes,
			const std::uint32_t samples, const std::uint32_t, void* user)
		{
			auto& audio = *static_cast<flac_audio*>(user);
			if (samples)
			{
				audio.frame_offsets.emplace_back(audio.frames.size());
				audio.frames.append(reinterpret_cast<const char*>(buffer), bytes);
			}

			return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
		}

		flac_audio encode_flac(const std::vector<FLAC__int32>& samples, const SndAssetBankEntry& entry)
		{
			const std::unique_ptr<FLAC__StreamEncoder, decltype(&FLAC__stream_encoder_delete)> encoder(
				FLAC__stream_encoder_new(), FLAC__stream_encoder_delete);

			FLAC__stream_encoder_set_channels(encoder.get(), entry.channelCount);
			FLAC__stream_encoder_set_bits_per_sample(encoder.get(), 16);
			FLAC__stream_encoder_set_sample_rate(encoder.get(), entry.frameRate);
			FLAC__stream_encoder_set_compression_level(encoder.get(), 5);
			FLAC__stream_encoder_set_blocksize(encoder.get(), 1024);
			FLAC__stream_encoder_set_total_samples_estimate(encoder.get(), entry.frameCount);

			flac_audio audio;
			if (FLAC__stream_encoder_init_stream(encoder.get(), write_flac, nullptr, nullptr, nullptr, &audio) != FLAC__STREAM_ENCODER_INIT_STATUS_OK
				|| !FLAC__stream_encoder_process_interleaved(encoder.get(), samples.data(), entry.frameCount)
				|| !FLAC__stream_encoder_finish(encoder.get()))
			{
				throw std::runtime_error(std::format("flac encoder: {}", FLAC__stream_encoder_get_resolved_state_string(encoder.get())));
			}

			return audio;
		}

		std::string build_seek_table(const flac_audio& audio)
		{
			const auto count = audio.frame_offsets.empty() ? 0 : (audio.frame_offsets.size() - 1) / 16;

			std::string table;
			for (auto i = 0ull; i < count; i++)
			{
				const SndAssetBankSeekPoint point{i * 16 * 1024, audio.frame_offsets[i * 16], 1024};
				table.append(reinterpret_cast<const char*>(&point), sizeof(point));
			}

			return table;
		}

		std::string_view get_prime(const flac_audio& audio)
		{
			const auto end = audio.frame_offsets.size() > 48 ? audio.frame_offsets[48] : audio.frames.size();
			return std::string_view(audio.frames).substr(0, std::min<std::size_t>(end, 0x20000));
		}

		converted_entry make_flac_entry(const SndAssetBankEntry& source, const std::string_view seek_table, const std::string_view frames)
		{
			converted_entry result{source};
			result.entry.size = static_cast<unsigned int>(frames.size());
			result.entry.seekTableSize = static_cast<unsigned int>(seek_table.size());
			result.entry.format = SND_ASSET_FORMAT_FLAC;
			result.payload.reserve(seek_table.size() + frames.size());
			result.payload.append(seek_table).append(frames);
			return result;
		}

		template <typename F>
		void for_each_entry(const std::size_t count, F&& convert)
		{
			std::atomic_size_t next = 0;
			const auto worker = [&]
			{
				for (auto i = next++; i < count; i = next++)
				{
					convert(i);
				}
			};

			std::vector<std::jthread> threads(std::max(1u, utils::flags::get_thread_count()));
			for (auto& thread : threads)
			{
				thread = std::jthread(worker);
			}
		}

		template <typename F>
		std::vector<converted_entry> convert_entries(const std::string_view data, const std::string& bank_name, F&& convert_opus_entry)
		{
			const auto entries = get_entries(data);
			for (const auto& entry : entries)
			{
				get_entry_bytes(data, entry);
			}

			std::vector<converted_entry> converted(entries.size());
			std::vector<std::string> errors(entries.size());

			for_each_entry(entries.size(), [&](const std::size_t i)
			{
				const auto& entry = entries[i];
				try
				{
					if (entry.format == SND_ASSET_FORMAT_OPUS)
					{
						converted[i] = convert_opus_entry(i, entry);
						return;
					}
				}
				catch (const std::exception& e)
				{
					errors[i] = e.what();
				}

				converted[i] = {entry, std::string(get_entry_bytes(data, entry))};
			});

			for (auto i = 0u; i < entries.size(); i++)
			{
				if (!errors[i].empty())
				{
					ZONETOOL_WARNING("Sound asset 0x%08X in \"%s\" keeps its Opus data: %s", entries[i].id, bank_name.data(), errors[i].data());
				}
			}

			return converted;
		}

		std::string build_bank(const std::string_view source, const std::vector<converted_entry>& entries)
		{
			const auto& source_header = *get_header(source);
			const auto align = [](std::string& data)
			{
				data.resize((data.size() + 0xFFF) & ~0xFFFull);
			};

			std::string result(source.substr(0, sizeof(SndAssetBankHeader)));
			align(result);

			std::vector<SndAssetBankEntry> table;
			for (const auto& converted : entries)
			{
				auto& entry = table.emplace_back(converted.entry);
				entry.offset = result.size();
				result.append(converted.payload);
			}

			const auto data_end = result.size();
			align(result);
			const auto entry_offset = result.size();
			result.append(reinterpret_cast<const char*>(table.data()), table.size() * sizeof(SndAssetBankEntry));
			align(result);
			const auto checksum_offset = result.size();
			result.append(source.substr(source_header.checksumOffset));

			const auto shift = checksum_offset - source_header.checksumOffset;
			auto& header = *reinterpret_cast<SndAssetBankHeader*>(result.data());
			header.fileSize = result.size();
			header.entryOffset = entry_offset;
			header.checksumOffset = checksum_offset;
			header.SourceChecksumOffset += header.SourceChecksumOffset ? shift : 0;
			header.AssetNameOffset += header.AssetNameOffset ? shift : 0;
			header.assetSectionSize = static_cast<unsigned int>(data_end - 0x1000);
			return result;
		}

		std::vector<std::string> find_streamed_files(const SndBank& bank)
		{
			if (!bank.zone || !*bank.zone)
			{
				return {};
			}

			const auto all_languages = !bank.soundLanguage || !std::strcmp(bank.soundLanguage, "all");
			if (!all_languages && !bank.gameLanguage)
			{
				return {};
			}

			const auto prefix = all_languages ? std::string{} : std::format("{}_", bank.gameLanguage);
			const std::array names{prefix + bank.zone + ".sabs", prefix + "patch_" + bank.zone + ".sabs"}; // sub_1B86FB0
			const auto files = game_files::get().list(".sabs");

			std::vector<std::string> found;
			for (const auto& name : names)
			{
				const auto file = std::ranges::find_if(files, [&](const std::string& path)
				{
					return std::filesystem::path(path).filename() == name;
				});

				if (file != files.end())
				{
					found.emplace_back(*file);
				}
			}

			return found;
		}

		bool file_has_opus(const std::string& path)
		{
			SndAssetBankHeader header{};
			if (!game_files::get().read(path, 0, sizeof(header), &header) || std::memcmp(&header.magic, "2UX#", 4)
				|| header.entrySize != sizeof(SndAssetBankEntry))
			{
				return false;
			}

			std::vector<SndAssetBankEntry> entries(header.entryCount);
			return game_files::get().read(path, header.entryOffset, entries.size() * sizeof(SndAssetBankEntry), entries.data())
				&& std::ranges::any_of(entries, [](const SndAssetBankEntry& entry)
				{
					return entry.format == SND_ASSET_FORMAT_OPUS;
				});
		}

		std::unique_ptr<streamed_bank> convert_streamed_bank(const std::string& path)
		{
			auto bank = std::make_unique<streamed_bank>();
			if (!file_has_opus(path) || !game_files::get().read(path, bank->data) || !has_opus(bank->data.data(), bank->data.size()))
			{
				return {};
			}

			const auto name = std::filesystem::path(path).filename().string();
			ZONETOOL_INFO("Converting Opus audio of \"%s\" to FLAC...", name.data());

			const std::string_view data = bank->data;
			bank->audio.resize(get_entries(data).size());
			const auto entries = convert_entries(data, name, [&](const std::size_t index, const SndAssetBankEntry& entry)
			{
				const auto packets = get_opus_packets(data, entry);
				auto audio = encode_flac(decode_opus(packets, entry), entry);
				auto converted = make_flac_entry(entry, build_seek_table(audio), audio.frames);
				bank->audio[index] = {entry.id, packets, std::move(audio)};
				return converted;
			});

			filesystem::file file("soundbank\\"s + name);
			file.open("wb");
			file.write(build_bank(data, entries));
			file.close();
			return bank;
		}

		const streamed_audio* find_prime_stream(const stream_index& streams, const SndAssetBankEntry& entry, const std::string_view packets)
		{
			if (entry.seekTableSize || packets.empty())
			{
				return nullptr;
			}

			const auto [begin, end] = streams.equal_range(entry.id);
			for (auto it = begin; it != end; ++it)
			{
				if (it->second->source.starts_with(packets))
				{
					return it->second;
				}
			}

			return nullptr;
		}

		void convert_loaded_bank(const StreamKey& key, const stream_index& streams)
		{
			ZONETOOL_INFO("Converting Opus audio of \"%s\" to FLAC...", key.name);

			std::atomic_size_t primes = 0;
			const std::string_view data(key.data.residentData, key.dataSize);
			const auto entries = convert_entries(data, key.name, [&](const std::size_t, const SndAssetBankEntry& entry)
			{
				const auto packets = get_opus_packets(data, entry);
				if (const auto* stream = find_prime_stream(streams, entry, packets))
				{
					primes++;
					return make_flac_entry(entry, {}, get_prime(stream->audio));
				}

				const auto audio = encode_flac(decode_opus(packets, entry), entry);
				return make_flac_entry(entry, build_seek_table(audio), audio.frames);
			});

			auto converted = build_bank(data, entries);
			auto converted_key = key;
			converted_key.data.residentData = converted.data();
			converted_key.dataSize = static_cast<unsigned int>(converted.size());
			stream_key::dump_data(&converted_key);

			ZONETOOL_INFO("Converted %zu sound assets of \"%s\", %zu primed from streamed audio", entries.size(), key.name, primes.load());
		}
	}

	bool has_opus(const char* data, const std::size_t size)
	{
		return std::ranges::any_of(get_entries({data, size}), [](const SndAssetBankEntry& entry)
		{
			return entry.format == SND_ASSET_FORMAT_OPUS;
		});
	}

	void convert_opus(const SndBank& bank)
	{
		std::vector<std::unique_ptr<streamed_bank>> streamed;
		stream_index streams;
		for (const auto& path : find_streamed_files(bank))
		{
			try
			{
				auto converted = convert_streamed_bank(path);
				if (!converted)
				{
					continue;
				}

				for (const auto& audio : converted->audio)
				{
					if (!audio.source.empty())
					{
						streams.emplace(audio.id, &audio);
					}
				}

				streamed.emplace_back(std::move(converted));
			}
			catch (const std::exception& e)
			{
				ZONETOOL_WARNING("Sound asset bank \"%s\" was not converted: %s", path.data(), e.what());
			}
		}

		auto* key = bank.streamInfo.loadedStreamKey;
		if (!key || !(key->flags & STREAM_KEY_RESIDENT) || !has_opus(key->data.residentData, key->dataSize))
		{
			return;
		}

		try
		{
			convert_loaded_bank(*key, streams);
		}
		catch (const std::exception& e)
		{
			ZONETOOL_WARNING("Sound asset bank \"%s\" was not converted: %s", key->name, e.what());
			stream_key::dump_data(key);
		}
	}
}
