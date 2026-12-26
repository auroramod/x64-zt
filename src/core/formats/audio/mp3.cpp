#include <std_include.hpp>
#include "mp3.hpp"

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <wrl/client.h>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "shlwapi.lib")

namespace zonetool::mp3
{
	namespace
	{
		using Microsoft::WRL::ComPtr;

		constexpr auto audio_stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

		ComPtr<IMFSourceReader> create_reader(const std::string_view data)
		{
			ComPtr<IStream> stream;
			stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(data.data()), static_cast<UINT>(data.size())));

			ComPtr<IMFByteStream> byte_stream;
			ComPtr<IMFAttributes> attributes;
			ComPtr<IMFSourceReader> reader;
			if (!stream || FAILED(MFCreateMFByteStreamOnStream(stream.Get(), &byte_stream)) || FAILED(byte_stream.As(&attributes))
				|| FAILED(attributes->SetString(MF_BYTESTREAM_CONTENT_TYPE, L"audio/mpeg"))
				|| FAILED(MFCreateSourceReaderFromByteStream(byte_stream.Get(), nullptr, &reader)))
			{
				return nullptr;
			}
			return reader;
		}

		bool select_pcm(IMFSourceReader* reader, audio::pcm_format& format)
		{
			ComPtr<IMFMediaType> requested;
			ComPtr<IMFMediaType> selected;
			UINT32 channel_count = 0;
			UINT32 sample_rate = 0;
			if (FAILED(MFCreateMediaType(&requested))
				|| FAILED(requested->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio))
				|| FAILED(requested->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM))
				|| FAILED(requested->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16))
				|| FAILED(reader->SetCurrentMediaType(audio_stream, nullptr, requested.Get()))
				|| FAILED(reader->GetCurrentMediaType(audio_stream, &selected))
				|| FAILED(selected->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channel_count))
				|| FAILED(selected->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sample_rate)))
			{
				return false;
			}

			format.bits_per_sample = 16;
			format.channel_count = static_cast<std::uint16_t>(channel_count);
			format.sample_rate = sample_rate;
			format.block_align = static_cast<std::uint16_t>(channel_count * sizeof(std::int16_t));
			return true;
		}

		bool read_samples(IMFSourceReader* reader, std::string& samples)
		{
			while (true)
			{
				DWORD flags = 0;
				ComPtr<IMFSample> sample;
				if (FAILED(reader->ReadSample(audio_stream, 0, nullptr, &flags, nullptr, &sample)) || flags & MF_SOURCE_READERF_ERROR)
				{
					return false;
				}
				if (sample)
				{
					ComPtr<IMFMediaBuffer> buffer;
					BYTE* bytes = nullptr;
					DWORD size = 0;
					if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || FAILED(buffer->Lock(&bytes, nullptr, &size)))
					{
						return false;
					}
					samples.append(reinterpret_cast<const char*>(bytes), size);
					buffer->Unlock();
				}
				if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
				{
					return !samples.empty();
				}
			}
		}
	}

	std::optional<audio::wav_file> decode(const std::string_view data)
	{
		const auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		const auto uninitialize_com = gsl::finally([com]
		{
			if (SUCCEEDED(com))
			{
				CoUninitialize();
			}
		});

		if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE)))
		{
			return {};
		}
		const auto shutdown = gsl::finally([]
		{
			MFShutdown();
		});

		audio::wav_file result{};
		const auto reader = create_reader(data);
		if (!reader || !select_pcm(reader.Get(), result.format) || !read_samples(reader.Get(), result.samples))
		{
			return {};
		}
		return result;
	}
}
