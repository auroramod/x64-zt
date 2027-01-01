#include <std_include.hpp>
#include "xanim.hpp"

#include "streamed_data.hpp"

namespace zonetool::t10::converter::sat::xanim
{
	namespace
	{
		std::string convert_stream_data(std::string data)
		{
			XAnimStreamHeader source;
			target::XAnimStreamHeader header;
			std::memcpy(&source, data.data(), sizeof(source));
			std::ranges::copy(source.offsets, header.offsets);
			header.offsets[39] = -1;
			std::memcpy(data.data(), &header, sizeof(header));
			return data;
		}

		void convert_first_stream(const XAnimParts& asset, target::XAnimStream& stream, utils::memory::allocator& allocator)
		{
			if (stream.flags & target::SHADER_LOAD_DEF_RESIDENT)
			{
				const auto data = convert_stream_data(std::string(stream.data, stream.size));
				stream.data = allocator.allocate_array<char>(data.size());
				std::ranges::copy(data, stream.data);
				return;
			}

			const auto data = streamed_data::read(stream.size | static_cast<std::uint64_t>(stream.flags) << 32);
			if (!data || data->size() < sizeof(XAnimStreamHeader))
			{
				ZONETOOL_WARNING("The stream of xanim \"%s\" is not in the pack files", xhash_name(asset.name).data());
				return;
			}

			const auto key = streamed_data::dump(convert_stream_data(*data));
			stream.size = static_cast<unsigned int>(key);
			stream.flags = static_cast<unsigned int>(key >> 32);
		}

		target::XAnimStream* convert_streams(const XAnimParts& asset, utils::memory::allocator& allocator)
		{
			auto* result = convert_array<target::XAnimStream>(asset.streams, asset.streamCount, allocator, [](const XAnimStream& source, target::XAnimStream& stream)
			{
				copy_field(stream, source);
			});
			if (!result)
			{
				return nullptr;
			}

			convert_first_stream(asset, result[0], allocator);
			for (const auto& stream : std::span(result, asset.streamCount).subspan(1))
			{
				if (!(stream.flags & target::SHADER_LOAD_DEF_RESIDENT))
				{
					streamed_data::dump_entry(stream.size | static_cast<std::uint64_t>(stream.flags) << 32);
				}
			}
			return result;
		}
	}

	void dump(XAnimParts* asset)
	{
		utils::memory::allocator allocator;
		target::XAnimParts result{};
		copy_field(result.name, asset->name);
		result.randomDataShortCount = asset->randomDataShortCount;
		result.randomDataByteCount = asset->randomDataByteCount;
		result.indexCount = asset->indexCount;
		result.framerate = asset->framerate;
		result.frequency = asset->frequency;
		result.dataByteCount = asset->dataByteCount;
		result.dataShortCount = asset->dataShortCount;
		result.dataIntCount = asset->dataIntCount;
		result.randomDataIntCount = asset->randomDataIntCount;
		result.numframes = asset->numframes;
		copy_field(result.unknown28, asset->unknown28);
		copy_field(result.boneCounts, asset->boneCounts);
		result.flags = asset->flags;
		result.streamNotifyCount = asset->streamNotifyCount;
		result.assetType = asset->assetType;
		result.names = asset->names;
		result.nameCount = asset->nameCount;
		result.streamCount = asset->streamCount;
		result.unknown53 = asset->unknown5B;
		result.unknown54 = asset->unknown5C;
		result.unknown56 = asset->unknown5E[0];
		result.unknown57 = 2;
		result.streamSize = asset->streamSize;
		result.notifyCount = asset->notifyCount;
		copy_field(result.unknown5D, asset->unknown65);
		result.notify = same_layout<target::XAnimNotify>(asset->notify);
		result.streams = convert_streams(*asset, allocator);

		dump_target<target::xanim_parts>(target::ASSET_TYPE_XANIMPARTS, &result);
	}
}
