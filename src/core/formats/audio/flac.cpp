#include <std_include.hpp>
#include "flac.hpp"

#include <FLAC/metadata.h>
#include <FLAC/stream_encoder.h>

namespace zonetool::flac
{
	namespace
	{
		FLAC__StreamEncoderWriteStatus write(const FLAC__StreamEncoder*, const FLAC__byte buffer[], const std::size_t bytes,
			const std::uint32_t, const std::uint32_t, void* user)
		{
			auto& stream = *static_cast<std::ostringstream*>(user);
			stream.write(reinterpret_cast<const char*>(buffer), static_cast<std::streamsize>(bytes));
			return stream ? FLAC__STREAM_ENCODER_WRITE_STATUS_OK : FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
		}

		FLAC__StreamEncoderSeekStatus seek(const FLAC__StreamEncoder*, const FLAC__uint64 offset, void* user)
		{
			auto& stream = *static_cast<std::ostringstream*>(user);
			stream.seekp(static_cast<std::streamoff>(offset));
			return stream ? FLAC__STREAM_ENCODER_SEEK_STATUS_OK : FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;
		}

		FLAC__StreamEncoderTellStatus tell(const FLAC__StreamEncoder*, FLAC__uint64* offset, void* user)
		{
			*offset = static_cast<FLAC__uint64>(static_cast<std::ostringstream*>(user)->tellp());
			return FLAC__STREAM_ENCODER_TELL_STATUS_OK;
		}
	}

	std::optional<std::string> encode(const audio::wav_file& wav)
	{
		const auto& format = wav.format;
		if (format.bits_per_sample != 16 || !format.channel_count)
		{
			return {};
		}

		const auto* pcm = reinterpret_cast<const std::int16_t*>(wav.samples.data());
		const std::vector<FLAC__int32> samples(pcm, pcm + wav.samples.size() / sizeof(std::int16_t));
		const auto frame_count = samples.size() / format.channel_count;

		const std::unique_ptr<FLAC__StreamEncoder, decltype(&FLAC__stream_encoder_delete)> encoder(
			FLAC__stream_encoder_new(), FLAC__stream_encoder_delete);
		FLAC__stream_encoder_set_channels(encoder.get(), format.channel_count);
		FLAC__stream_encoder_set_bits_per_sample(encoder.get(), format.bits_per_sample);
		FLAC__stream_encoder_set_sample_rate(encoder.get(), format.sample_rate);
		FLAC__stream_encoder_set_compression_level(encoder.get(), 5);
		FLAC__stream_encoder_set_blocksize(encoder.get(), 1024);
		FLAC__stream_encoder_set_total_samples_estimate(encoder.get(), frame_count);

		const std::unique_ptr<FLAC__StreamMetadata, decltype(&FLAC__metadata_object_delete)> seektable(
			FLAC__metadata_object_new(FLAC__METADATA_TYPE_SEEKTABLE), FLAC__metadata_object_delete);
		FLAC__metadata_object_seektable_template_append_spaced_points_by_samples(seektable.get(), 16 * 1024, frame_count);
		FLAC__metadata_object_seektable_template_sort(seektable.get(), true);
		auto* metadata = seektable.get();
		FLAC__stream_encoder_set_metadata(encoder.get(), &metadata, 1);

		std::ostringstream stream(std::ios::binary);
		if (FLAC__stream_encoder_init_stream(encoder.get(), write, seek, tell, nullptr, &stream) != FLAC__STREAM_ENCODER_INIT_STATUS_OK
			|| !FLAC__stream_encoder_process_interleaved(encoder.get(), samples.data(), static_cast<std::uint32_t>(frame_count))
			|| !FLAC__stream_encoder_finish(encoder.get()))
		{
			return {};
		}

		return audio::add_flac_frame_size_block(stream.str());
	}
}
