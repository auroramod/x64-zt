#include <std_include.hpp>
#include "xanim.hpp"

namespace zonetool::t7
{
	namespace
	{
		std::size_t frame_index_size(const XAnimParts* asset)
		{
			return asset->numframes >= 256 ? sizeof(std::uint16_t) : sizeof(std::uint8_t);
		}

		void read_delta_trans(auto& reader, XAnimPartTrans*& field, const std::size_t index_size)
		{
			if (!reader.read_stream(field, 7, offsetof(XAnimPartTrans, u)))
			{
				return;
			}

			const auto trans = field;
			if (!trans->size)
			{
				reader.read_bytes(sizeof(trans->u.frame0));
				return;
			}

			reader.read_bytes(offsetof(XAnimPartTransFrames, indices));
			reader.read_bytes(index_size * (trans->size + 1));

			if (trans->smallTrans)
			{
				reader.read_stream(trans->u.frames.frames._1, 0, sizeof(*trans->u.frames.frames._1), trans->size + 1);
			}
			else
			{
				reader.read_stream(trans->u.frames.frames._2, 3, sizeof(*trans->u.frames.frames._2), trans->size + 1);
			}
		}

		template <typename T>
		void read_delta_quat(auto& reader, T*& field, const std::size_t index_size)
		{
			if (!reader.read_stream(field, 7, offsetof(T, u)))
			{
				return;
			}

			const auto quat = field;
			if (!quat->size)
			{
				reader.read_bytes(sizeof(quat->u.frame0));
				return;
			}

			reader.read_bytes(sizeof(quat->u.frames.frames));
			reader.read_bytes(index_size * (quat->size + 1));
			reader.read_stream(quat->u.frames.frames, 3, sizeof(*quat->u.frames.frames), quat->size + 1);
		}

		void read_notify(auto& reader, XAnimNotifyInfo*& field, const std::uint8_t count)
		{
			if (const auto notify = reader.read_array(field, 3, count))
			{
				for (auto i = 0; i < count; i++)
				{
					reader.read_script_string(notify[i].type);
					reader.read_script_string(notify[i].param1);
					reader.read_script_string(notify[i].param2);
				}
			}
		}

		template <typename T>
		void read_memmapped(auto& reader, T*& field, const std::size_t alignment, const std::size_t count)
		{
			reader.push_stream(XFILE_BLOCK_MEMMAPPED);
			reader.read_array(field, alignment, count);
			reader.pop_stream();
		}
	}

	void xanim_parts::read(auto& reader, XAnimParts* asset)
	{
		reader.read_string(asset->name);
		reader.read_script_string_array(asset->names, asset->boneCount[TotalBoneCount]);
		read_notify(reader, asset->notify, asset->notifyCount);
		read_notify(reader, asset->startupNotify, asset->startupNotifyCount);
		read_notify(reader, asset->shutdownNotify, asset->shutdownNotifyCount);

		const auto index_size = frame_index_size(asset);
		if (const auto delta_part = reader.read_single(asset->deltaPart, 7))
		{
			read_delta_trans(reader, delta_part->trans, index_size);
			read_delta_quat(reader, delta_part->quat2, index_size);
			read_delta_quat(reader, delta_part->quat, index_size);
		}

		read_memmapped(reader, asset->dataByte, 0, asset->dataByteCount);
		read_memmapped(reader, asset->dataShort, 1, asset->dataShortCount);
		read_memmapped(reader, asset->dataInt, 3, asset->dataIntCount);
		read_memmapped(reader, asset->randomDataShort, 1, asset->randomDataShortCount);
		read_memmapped(reader, asset->randomDataByte, 0, asset->randomDataByteCount);
		read_memmapped(reader, asset->randomDataInt, 3, asset->randomDataIntCount);
		reader.read_array(asset->extraChannelData, 0, asset->extraChannelDataCount);
		reader.read_stream(asset->indices.data, index_size - 1, index_size, asset->indexCount);
		reader.read_array(asset->ikPitchLayers, 3, asset->numIKPitchLayers);
		reader.read_array(asset->ikPitchBones, 3, asset->numIKPitchBones);
	}
}

namespace zonetool::t7
{
	template void xanim_parts::read(zone_reader&, XAnimParts*);
	template void xanim_parts::read(zone_script_writer&, XAnimParts*);
}
