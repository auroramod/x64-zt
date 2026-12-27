#include <std_include.hpp>

#include "../include.hpp"
#include "xanim.hpp"
#include "xmodel.hpp"

#include <formats/archives/xpak.hpp>
#include <io/filesystem.hpp>
#include <jup/xpak.hpp>
#include <utils/io.hpp>

namespace zonetool::jup::converter::t10::xanim
{
	namespace
	{
		namespace target = zonetool::t10;

		constexpr std::array zero_offsets = {4, 5, 6, 8, 9, 10, 12, 17, 19, 23};

		class stream_writer
		{
		public:
			stream_writer()
			{
				std::ranges::fill(this->header_.offsets, -1);
				for (const auto index : zero_offsets)
				{
					this->header_.offsets[index] = 0;
				}

				this->data_.resize(sizeof(this->header_));
			}

			void set(const target::XAnimStreamOffset index, const int value)
			{
				this->header_.offsets[index] = value;
			}

			template <typename T>
			void write(const target::XAnimStreamOffset index, const T* source, const std::size_t count)
			{
				if (!count)
				{
					return;
				}

				this->align(alignof(T));
				this->set(index, static_cast<int>(this->data_.size()));
				this->data_.append(reinterpret_cast<const char*>(source), count * sizeof(T));
			}

			std::string finish()
			{
				this->data_.append(0x10, '\0');
				this->align(0x10);
				std::memcpy(this->data_.data(), &this->header_, sizeof(this->header_));
				return std::move(this->data_);
			}

		private:
			target::XAnimStreamHeader header_{};
			std::string data_;

			void align(const std::size_t alignment)
			{
				this->data_.resize((this->data_.size() + alignment - 1) / alignment * alignment);
			}
		};

		std::optional<std::string> read_stream(const XAnimParts* asset)
		{
			const auto& stream = asset->data.streams[0];
			if (asset->data.flags & 1)
			{
				return xpak::read(reinterpret_cast<std::uint64_t>(stream.data));
			}

			return std::string(reinterpret_cast<const char*>(stream.data), stream.size);
		}

		template <typename T>
		bool write_source(stream_writer& writer, const target::XAnimStreamOffset index, const std::string& source, const unsigned int offset, const std::size_t count)
		{
			if (count && offset + count * sizeof(T) > source.size())
			{
				return false;
			}

			writer.write(index, reinterpret_cast<const T*>(source.data() + offset), count);
			return true;
		}

		void write_notifies(stream_writer& writer, const XAnimParts* asset, target::XAnimParts& result, utils::memory::allocator& allocator)
		{
			std::vector<scr_string_t> names;
			std::vector<target::XAnimStreamNotify> notifies;
			for (const auto& notify : std::span(asset->notify, asset->notifyCount))
			{
				auto name = std::ranges::find(names, notify.name);
				if (name == names.end())
				{
					name = names.insert(names.end(), notify.name);
				}

				auto& converted = notifies.emplace_back();
				converted.nameIndex = static_cast<unsigned short>(std::distance(names.begin(), name));
				converted.time = notify.time;
				converted.unknownE = 0x40;
			}

			writer.write(target::XANIM_STREAM_NOTIFY, notifies.data(), notifies.size());
			writer.set(target::XANIM_STREAM_NOTIFY_NAME_COUNT, static_cast<int>(names.size()));

			result.streamNotifyCount = asset->notifyCount;
			result.nameCount = static_cast<unsigned short>(names.size());
			result.names = allocator.allocate_array<target::scr_string_t>(names.size());
			std::ranges::transform(names, result.names, [](const scr_string_t name) { return static_cast<target::scr_string_t>(name); });
		}

		std::optional<std::string> convert_stream(const XAnimParts* asset, target::XAnimParts& result, utils::memory::allocator& allocator)
		{
			std::string source;
			if (asset->data.streamCount)
			{
				auto data = read_stream(asset);
				if (!data)
				{
					return {};
				}
				source = std::move(*data);
			}

			const auto& data = asset->data;
			stream_writer writer;
			if (!write_source<std::uint8_t>(writer, target::XANIM_STREAM_DATA_BYTE, source, data.dataByteOffset, asset->dataByteCount)
				|| !write_source<std::uint16_t>(writer, target::XANIM_STREAM_DATA_SHORT, source, data.dataShortOffset, asset->dataShortCount)
				|| !write_source<std::uint32_t>(writer, target::XANIM_STREAM_DATA_INT, source, data.dataIntOffset, asset->dataIntCount))
			{
				return {};
			}

			const auto bone_count = asset->boneCount[PART_TYPE_ALL];
			auto unresolved = 0u;
			writer.write(target::XANIM_STREAM_BONE_NAMES, xmodel::convert_bone_names(asset->names, bone_count, unresolved, allocator), bone_count);
			if (unresolved)
			{
				ZONETOOL_WARNING("xanim \"%s\": %u bone names have no known string", xhash_name(asset->name).data(), unresolved);
			}

			if (asset->deltaPart)
			{
				constexpr std::array<std::uint64_t, 3> empty_delta_part{};
				writer.write(target::XANIM_STREAM_DELTA_PART, empty_delta_part.data(), empty_delta_part.size());
			}

			write_notifies(writer, asset, result, allocator);

			if (!write_source<std::uint8_t>(writer, target::XANIM_STREAM_RANDOM_DATA_BYTE, source,
					asset->randomDataByteCount ? data.randomDataByteOffsets[0] : 0, asset->randomDataByteCount)
				|| !write_source<std::uint16_t>(writer, target::XANIM_STREAM_RANDOM_DATA_SHORT, source,
					asset->randomDataShortCount ? data.randomDataShortOffsets[0] : 0, asset->randomDataShortCount))
			{
				return {};
			}

			return writer.finish();
		}

		target::XAnimParts* convert(const XAnimParts* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::XAnimParts>();
			result->name.value = asset->name.value;
			result->randomDataShortCount = asset->randomDataShortCount;
			result->randomDataByteCount = asset->randomDataByteCount;
			result->framerate = asset->framerate;
			result->frequency = asset->frequency;
			result->dataByteCount = asset->dataByteCount;
			result->dataShortCount = asset->dataShortCount;
			result->dataIntCount = asset->dataIntCount;
			result->numframes = asset->numframes;
			result->flags = asset->flags;
			std::ranges::copy(asset->boneCount, result->boneCounts);
			result->assetType = asset->assetType;
			result->unknown5C = 10;

			const auto data = convert_stream(asset, *result, allocator);
			if (!data)
			{
				return nullptr;
			}

			const auto key = zonetool::xpak::make_key(*data);
			const auto path = filesystem::get_dump_path() + zonetool::xpak::get_entry_name(key);
			if (!utils::io::write_file(path, *data))
			{
				ZONETOOL_WARNING("Cannot write \"%s\"", path.data());
			}

			result->streamSize = static_cast<unsigned int>(data->size());
			result->streamCount = 1;
			result->streams = allocator.allocate<target::XAnimStream>();
			std::memcpy(&result->streams->size, &key, sizeof(key));
			return result;
		}
	}

	bool is_supported(const XAnimParts* asset)
	{
		const auto* delta = asset->deltaPart;
		return asset->data.streamCount <= 1 && !asset->indexCount && !asset->randomDataIntCount && !asset->unknown30 && !asset->unknown38
			&& !asset->blendShapeWeightCount && (!delta || (!delta->trans && !delta->quat2 && !delta->quat))
			&& std::ranges::none_of(std::span(asset->notify, asset->notifyCount), [](const XAnimPartsNotify& notify) { return notify.paramCount != 0; });
	}

	void dump(XAnimParts* asset)
	{
		const auto name = xhash_name(asset->name);
		if (!is_supported(asset))
		{
			ZONETOOL_WARNING("xanim \"%s\": root motion, long tracks, blend shapes and notify parameters have no T10 conversion", name.data());
			return;
		}

		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		if (!converted)
		{
			ZONETOOL_ERROR("xanim \"%s\": cannot read the stream", name.data());
			return;
		}

		target::xanim_parts::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_XANIMPARTS), target::get_asset_name(target::ASSET_TYPE_XANIMPARTS, converted));
	}
}
