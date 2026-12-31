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

				this->write_bytes(index, source, count * sizeof(T), alignof(T));
			}

			void write_bytes(const target::XAnimStreamOffset index, const void* source, const std::size_t size, const std::size_t alignment)
			{
				this->align(alignment);
				this->set(index, static_cast<int>(this->data_.size()));
				this->data_.append(static_cast<const char*>(source), size);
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

		template <typename T>
		void write_delta_quat(stream_writer& writer, const T* quat, const std::size_t index_size,
			const target::XAnimStreamOffset index, const target::XAnimStreamOffset frames_index)
		{
			if (!quat)
			{
				return;
			}

			T header{};
			header.size = quat->size;
			if (!quat->size)
			{
				std::memcpy(header.u.frame0, quat->u.frame0, sizeof(header.u.frame0));
				writer.write(index, &header, 1);
				return;
			}

			const auto count = quat->size + 1u;
			constexpr auto indices_offset = offsetof(T, u) + sizeof(quat->u.frames.frames);
			std::string data(reinterpret_cast<const char*>(&header), indices_offset);
			data.append(reinterpret_cast<const char*>(&quat->u.frames.indices), count * index_size);
			writer.write_bytes(index, data.data(), data.size(), alignof(T));
			writer.write_bytes(frames_index, quat->u.frames.frames, count * sizeof(*quat->u.frames.frames), alignof(short));
		}

		void write_delta_trans(stream_writer& writer, const XAnimPartTrans* trans, const std::size_t index_size)
		{
			if (!trans)
			{
				return;
			}

			XAnimPartTrans header{};
			header.size = trans->size;
			header.smallTrans = trans->smallTrans;
			if (!trans->size)
			{
				std::memcpy(&header.u.frame0, &trans->u.frame0, sizeof(header.u.frame0));
				writer.write_bytes(target::XANIM_STREAM_DELTA_TRANS, &header, offsetof(XAnimPartTrans, u) + sizeof(header.u.frame0), alignof(XAnimPartTrans));
				return;
			}

			const auto& frames = trans->u.frames;
			const auto count = trans->size + 1u;
			std::memcpy(&header.u.frames.mins, &frames.mins, sizeof(frames.mins));
			std::memcpy(&header.u.frames.size, &frames.size, sizeof(frames.size));
			std::string data(reinterpret_cast<const char*>(&header), offsetof(XAnimPartTrans, u) + offsetof(XAnimPartTransFrames, indices));
			data.append(reinterpret_cast<const char*>(&frames.indices), count * index_size);
			writer.write_bytes(target::XANIM_STREAM_DELTA_TRANS, data.data(), data.size(), alignof(XAnimPartTrans));
			if (trans->smallTrans)
			{
				writer.write(target::XANIM_STREAM_DELTA_TRANS_BYTE_FRAMES, frames.frames._1, count);
			}
			else
			{
				writer.write(target::XANIM_STREAM_DELTA_TRANS_SHORT_FRAMES, frames.frames._2, count);
			}
		}

		void write_delta_part(stream_writer& writer, const XAnimParts* asset, const std::size_t index_size)
		{
			if (!asset->deltaPart)
			{
				return;
			}

			constexpr std::array<std::uint64_t, 3> empty_delta_part{};
			writer.write(target::XANIM_STREAM_DELTA_PART, empty_delta_part.data(), empty_delta_part.size());
			write_delta_trans(writer, asset->deltaPart->trans, index_size);
			write_delta_quat(writer, asset->deltaPart->quat, index_size, target::XANIM_STREAM_DELTA_QUAT, target::XANIM_STREAM_DELTA_QUAT_FRAMES);
			write_delta_quat(writer, asset->deltaPart->quat2, index_size, target::XANIM_STREAM_DELTA_QUAT2, target::XANIM_STREAM_DELTA_QUAT2_FRAMES);
		}

		void write_unknown30(stream_writer& writer, const XAnimParts* asset)
		{
			if (!asset->unknown30)
			{
				return;
			}

			const auto& source = *asset->unknown30;
			auto header = source;
			header.unknown0 = nullptr;
			header.unknown8 = nullptr;
			header.unknown10 = nullptr;
			writer.write(target::XANIM_STREAM_UNKNOWN30, &header, 1);
			writer.write(target::XANIM_STREAM_UNKNOWN30_UNKNOWN0, source.unknown0, source.unknown0Count);
			writer.write(target::XANIM_STREAM_UNKNOWN30_UNKNOWN8, source.unknown8, source.unknown8Count);
			writer.write(target::XANIM_STREAM_UNKNOWN30_UNKNOWN10, source.unknown10, (asset->numframes + 1) * source.unknown10Count);
		}

		bool is_audio_notify(const XAnimPartsNotify& notify)
		{
			constexpr std::array types = {1, 2, 2, 1};
			return notify.paramCount == types.size() && std::string_view(SL_ConvertToString(notify.name)) == "AudioOneShot"
				&& std::ranges::equal(std::span(notify.params, notify.paramCount), types, {}, &XAnimNotifyParam::type);
		}

		std::vector<target::XAnimStreamNotifyParam> convert_audio_params(const XAnimPartsNotify& notify, const unsigned short alias)
		{
			const auto number = [](const float value)
			{
				target::XAnimStreamNotifyParam param{target::XANIM_STREAM_NOTIFY_PARAM_FLOAT};
				param.number = value;
				return param;
			};
			const auto integer = [](const std::uint64_t value)
			{
				return target::XAnimStreamNotifyParam{target::XANIM_STREAM_NOTIFY_PARAM_INT, 0, value};
			};

			const auto* tag = SL_ConvertToString(notify.params[3].value);
			return {
				{target::XANIM_STREAM_NOTIFY_PARAM_STRING, 0, alias},
				number(std::bit_cast<float>(notify.params[1].value)),
				number(std::bit_cast<float>(notify.params[2].value)),
				{target::XANIM_STREAM_NOTIFY_PARAM_BONE, 0, tag && *tag ? xmodel::bone_hash_64(tag) : 0},
				integer(0), integer(0), integer(1), integer(1), integer(1), integer(0),
				number(1.0f), number(0.0f), number(0.0f), number(0.0f),
			};
		}

		void write_notifies(stream_writer& writer, const XAnimParts* asset, target::XAnimParts& result, utils::memory::allocator& allocator)
		{
			std::vector<scr_string_t> names;
			std::vector<target::XAnimStreamNotify> notifies;
			std::vector<target::XAnimStreamNotifyParam> params;
			const auto add_name = [&](const scr_string_t name)
			{
				const auto existing = std::ranges::find(names, name);
				const auto index = static_cast<unsigned short>(std::distance(names.begin(), existing));
				if (existing == names.end())
				{
					names.emplace_back(name);
				}
				return index;
			};

			for (const auto& notify : std::span(asset->notify, asset->notifyCount))
			{
				auto& converted = notifies.emplace_back();
				converted.nameIndex = add_name(notify.name);
				converted.time = notify.time;
				converted.flags = target::XANIM_STREAM_NOTIFY_DEFAULT;
				if (notify.paramCount)
				{
					const auto audio = convert_audio_params(notify, add_name(notify.params[0].value));
					converted.flags |= target::XANIM_STREAM_NOTIFY_CUSTOM_PARAMS;
					converted.firstParam = static_cast<unsigned short>(params.size());
					converted.paramCount = static_cast<unsigned char>(audio.size());
					params.insert(params.end(), audio.begin(), audio.end());
				}
			}

			writer.write(target::XANIM_STREAM_NOTIFY, notifies.data(), notifies.size());
			writer.write(target::XANIM_STREAM_NOTIFY_PARAMS, params.data(), params.size());
			writer.set(target::XANIM_STREAM_NOTIFY_COUNTS, static_cast<int>(names.size() | params.size() << 16));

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

			const auto index_size = asset->numframes >= 256 ? sizeof(unsigned short) : sizeof(unsigned char);
			writer.write(target::XANIM_STREAM_INDICES, reinterpret_cast<const std::uint8_t*>(asset->indices.data), asset->indexCount * index_size);
			write_delta_part(writer, asset, index_size);
			write_unknown30(writer, asset);
			writer.write(target::XANIM_STREAM_BLEND_SHAPE_NAMES, asset->blendShapeWeightNames, asset->blendShapeWeightCount);
			writer.write(target::XANIM_STREAM_BLEND_SHAPE_WEIGHTS, asset->blendShapeWeights, asset->blendShapeWeightCount * (asset->numframes + 1));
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
			result->indexCount = asset->indexCount;
			result->framerate = asset->framerate;
			result->frequency = asset->frequency;
			result->dataByteCount = asset->dataByteCount;
			result->dataShortCount = asset->dataShortCount;
			result->dataIntCount = asset->dataIntCount;
			result->numframes = asset->numframes;
			result->flags = asset->flags;
			std::ranges::copy(asset->boneCount, result->boneCounts);
			result->assetType = asset->assetType;
			result->ikType = asset->ikType;
			result->fingerPoseType = asset->fingerPoseType;
			result->blendShapeWeightCount = asset->blendShapeWeightCount;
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
		return asset->data.streamCount <= 1 && !asset->randomDataIntCount && !asset->unknown38
			&& std::ranges::all_of(std::span(asset->notify, asset->notifyCount), [](const XAnimPartsNotify& notify) { return !notify.paramCount || is_audio_notify(notify); });
	}

	void dump(XAnimParts* asset)
	{
		const auto name = xhash_name(asset->name);
		if (!is_supported(asset))
		{
			ZONETOOL_WARNING("xanim \"%s\": multiple streams, int keys and non-audio notify parameters have no T10 conversion", name.data());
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
