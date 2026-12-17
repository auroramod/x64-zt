#include <std_include.hpp>
#include "../include.hpp"
#include "xanim.hpp"

#include <iw6/assets/xanim.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace xanim
	{
		zonetool::iw6::XAnimParts* GenerateIW6XAnimParts(XAnimParts* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 XAnimParts structure
			const auto iw6_asset = mem.allocate<zonetool::iw6::XAnimParts>();

			iw6_asset->name = asset->name.get();
			iw6_asset->dataByteCount = asset->dataByteCount;
			iw6_asset->dataShortCount = asset->dataShortCount;
			iw6_asset->dataIntCount = asset->dataIntCount;
			iw6_asset->randomDataByteCount = asset->randomDataByteCount;
			iw6_asset->randomDataIntCount = asset->randomDataIntCount;
			iw6_asset->numframes = asset->numframes;
			iw6_asset->flags = asset->flags;
			memcpy(&iw6_asset->boneCount, &asset->boneCount, sizeof(asset->boneCount));
			iw6_asset->notifyCount = asset->notifyCount;
			iw6_asset->assetType = asset->assetType;
			//iw6_asset->ikType = asset->ikType;
			iw6_asset->randomDataShortCount = asset->randomDataShortCount;
			iw6_asset->indexCount = asset->indexCount;
			iw6_asset->framerate = asset->framerate;
			iw6_asset->frequency = asset->frequency;
			iw6_asset->names = mem.allocate_array<zonetool::iw6::scr_string_t>(iw6_asset->boneCount[9]);
			for (auto i = 0; i < iw6_asset->boneCount[9]; i++)
			{
				iw6_asset->names[i] = static_cast<zonetool::iw6::scr_string_t>(asset->names[i]);
			}
			iw6_asset->dataByte = reinterpret_cast<char*>(native(asset->dataByte));
			iw6_asset->dataShort = reinterpret_cast<short*>(native(asset->dataShort));
			iw6_asset->dataInt = reinterpret_cast<int*>(native(asset->dataInt));
			iw6_asset->randomDataShort = reinterpret_cast<short*>(native(asset->randomDataShort));
			iw6_asset->randomDataByte = reinterpret_cast<unsigned char*>(native(asset->randomDataByte));
			iw6_asset->randomDataInt = reinterpret_cast<int*>(native(asset->randomDataInt));

			iw6_asset->indices.data = reinterpret_cast<void*>(native(asset->indices.data));

			iw6_asset->notify = mem.allocate_array<zonetool::iw6::XAnimNotifyInfo>(iw6_asset->notifyCount);
			for (auto i = 0; i < asset->notifyCount; i++)
			{
				iw6_asset->notify[i].name = static_cast<zonetool::iw6::scr_string_t>(asset->notify[i].name);
				iw6_asset->notify[i].time = asset->notify[i].time;
			}

			if (asset->deltaPart)
			{
				iw6_asset->deltaPart = mem.allocate<zonetool::iw6::XAnimDeltaPart>();
				if (asset->deltaPart->trans)
				{
					auto extra_size = 0;

					if (asset->deltaPart->trans->size)
					{
						if (asset->numframes >= 256)
						{
							extra_size += (asset->deltaPart->trans->size * 2) + 2;
						}
						else
						{
							extra_size += asset->deltaPart->trans->size + 1;
						}
					}

					iw6_asset->deltaPart->trans = mem.manual_allocate<zonetool::iw6::XAnimPartTrans>(sizeof(zonetool::iw6::XAnimPartTrans) + extra_size);

					iw6_asset->deltaPart->trans->size = asset->deltaPart->trans->size;
					iw6_asset->deltaPart->trans->smallTrans = static_cast<unsigned short>(asset->deltaPart->trans->smallTrans);

					if (asset->deltaPart->trans->size)
					{
						for (auto i = 0; i < 3; i++)
						{
							iw6_asset->deltaPart->trans->u.frames.mins[i] = asset->deltaPart->trans->u.frames.mins[i];
							iw6_asset->deltaPart->trans->u.frames.size[i] = asset->deltaPart->trans->u.frames.size[i];
						}
						if (asset->numframes >= 256)
						{
							for (auto i = 0; i < asset->deltaPart->trans->size + 1; i++)
							{
								iw6_asset->deltaPart->trans->u.frames.indices._2[i] = asset->deltaPart->trans->u.frames.indices._2[i];
							}
						}
						else
						{
							for (auto i = 0; i < asset->deltaPart->trans->size + 1; i++)
							{
								iw6_asset->deltaPart->trans->u.frames.indices._1[i] = static_cast<unsigned char>(asset->deltaPart->trans->u.frames.indices._1[i]);
							}
						}
						if (asset->deltaPart->trans->u.frames.frames._1)
						{
							if (asset->deltaPart->trans->smallTrans)
							{
								iw6_asset->deltaPart->trans->u.frames.frames._1 = mem.allocate_array<unsigned char[3]>(asset->deltaPart->trans->size + 1);
								for (auto i = 0; i < asset->deltaPart->trans->size + 1; i++)
								{
									iw6_asset->deltaPart->trans->u.frames.frames._1[i][0] = static_cast<unsigned char>(asset->deltaPart->trans->u.frames.frames._1[i][0]);
									iw6_asset->deltaPart->trans->u.frames.frames._1[i][1] = static_cast<unsigned char>(asset->deltaPart->trans->u.frames.frames._1[i][1]);
									iw6_asset->deltaPart->trans->u.frames.frames._1[i][2] = static_cast<unsigned char>(asset->deltaPart->trans->u.frames.frames._1[i][2]);
								}
							}
							else
							{
								iw6_asset->deltaPart->trans->u.frames.frames._2 = mem.allocate_array<unsigned short[3]>(asset->deltaPart->trans->size + 1);
								for (auto i = 0; i < asset->deltaPart->trans->size + 1; i++)
								{
									iw6_asset->deltaPart->trans->u.frames.frames._2[i][0] = asset->deltaPart->trans->u.frames.frames._2[i][0];
									iw6_asset->deltaPart->trans->u.frames.frames._2[i][1] = asset->deltaPart->trans->u.frames.frames._2[i][1];
									iw6_asset->deltaPart->trans->u.frames.frames._2[i][2] = asset->deltaPart->trans->u.frames.frames._2[i][2];
								}
							}
						}
					}
					else
					{
						for (auto i = 0; i < 3; i++)
						{
							iw6_asset->deltaPart->trans->u.frame0[i] = asset->deltaPart->trans->u.frame0[i];
						}
					}
				}

				if (asset->deltaPart->quat)
				{
					auto extra_size = 0;

					if (asset->deltaPart->quat->size)
					{
						if (asset->numframes >= 256)
						{
							extra_size += (asset->deltaPart->quat->size * 2) + 2;
						}
						else
						{
							extra_size += asset->deltaPart->quat->size + 1;
						}
					}
					else
					{
						// quat data contains 4 extra bytes
						extra_size += 4;
					}

					iw6_asset->deltaPart->quat = mem.manual_allocate<zonetool::iw6::XAnimDeltaPartQuat>(sizeof(zonetool::iw6::XAnimDeltaPartQuat) + extra_size);
					iw6_asset->deltaPart->quat->size = asset->deltaPart->quat->size;

					if (asset->deltaPart->quat->size)
					{
						if (asset->numframes >= 256)
						{
							for (auto i = 0; i < asset->deltaPart->quat->size + 1; i++)
							{
								iw6_asset->deltaPart->quat->u.frames.indices._2[i] = asset->deltaPart->quat->u.frames.indices._2[i];
							}
						}
						else
						{
							for (auto i = 0; i < asset->deltaPart->quat->size + 1; i++)
							{
								iw6_asset->deltaPart->quat->u.frames.indices._1[i] = static_cast<unsigned char>(asset->deltaPart->quat->u.frames.indices._1[i]);
							}
						}
						if (asset->deltaPart->quat->u.frames.frames)
						{
							iw6_asset->deltaPart->quat->u.frames.frames = mem.allocate_array<short[4]>(asset->deltaPart->quat->size + 1);
							for (auto i = 0; i < asset->deltaPart->quat->size + 1; i++)
							{
								iw6_asset->deltaPart->quat->u.frames.frames[i][0] = asset->deltaPart->quat->u.frames.frames[i][0];
								iw6_asset->deltaPart->quat->u.frames.frames[i][1] = asset->deltaPart->quat->u.frames.frames[i][1];
							}
						}
					}
					else
					{
						for (auto i = 0; i < 2; i++)
						{
							iw6_asset->deltaPart->quat->u.frame0[i] = asset->deltaPart->quat->u.frame0[i];
						}
					}
				}
			}

			return iw6_asset;
		}

		zonetool::iw6::XAnimParts* convert(XAnimParts* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 anims
			return GenerateIW6XAnimParts(asset, allocator);
		}

		void dump(XAnimParts* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::xanim_parts::dump(converted_asset);
		}
	}
}
