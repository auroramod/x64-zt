#include <std_include.hpp>

#include "../include.hpp"
#include "xanim.hpp"

#include <h1/assets/xanim.hpp>

namespace zonetool::iw7::converter::h1::xanim
{
	namespace
	{
		std::unordered_set<std::string> dumped_anims;

		zonetool::h1::XAnimParts* convert(XAnimParts* asset, utils::memory::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::h1::XAnimParts>();
			new_asset->name = asset->name;
			new_asset->dataByteCount = asset->dataByteCount;
			new_asset->dataShortCount = asset->dataShortCount;
			new_asset->dataIntCount = asset->dataIntCount;
			new_asset->numframes = asset->numframes;
			new_asset->flags = asset->flags & (ANIM_LOOP | ANIM_DELTA | ANIM_DELTA_3D | ANIM_DEFAULT);
			std::memcpy(new_asset->boneCount, asset->boneCount, sizeof(asset->boneCount));
			new_asset->notifyCount = asset->notifyCount;
			new_asset->assetType = asset->assetType;
			new_asset->ikType = asset->ikType;
			new_asset->randomDataByteCount = asset->randomDataByteCount;
			new_asset->randomDataShortCount = asset->randomDataShortCount;
			new_asset->randomDataIntCount = asset->randomDataIntCount;
			new_asset->indexCount = asset->indexCount;
			new_asset->framerate = asset->framerate;
			new_asset->frequency = asset->frequency;
			new_asset->names = reinterpret_cast<zonetool::h1::scr_string_t*>(asset->names);
			new_asset->dataByte = asset->dataByte;
			new_asset->dataShort = asset->dataShort;
			new_asset->dataInt = asset->dataInt;
			new_asset->randomDataShort = asset->randomDataShort;
			new_asset->randomDataByte = reinterpret_cast<unsigned char*>(asset->randomDataByte);
			new_asset->randomDataInt = asset->randomDataInt;
			new_asset->indices.data = asset->indices.data;
			new_asset->notify = reinterpret_cast<zonetool::h1::XAnimNotifyInfo*>(asset->notify);
			new_asset->deltaPart = reinterpret_cast<zonetool::h1::XAnimDeltaPart*>(asset->deltaPart);
			return new_asset;
		}
	}

	bool dump_used(const std::string& name)
	{
		if (dumped_anims.contains(name))
		{
			return true;
		}

		const auto asset = db_find_x_asset_header_safe(ASSET_TYPE_XANIMPARTS, name).parts;
		if (!asset)
		{
			return false;
		}

		utils::memory::allocator allocator;
		zonetool::h1::xanim_parts::dump(convert(asset, allocator));
		add_csv_row(zonetool::h1::type_to_string(zonetool::h1::ASSET_TYPE_XANIMPARTS), asset->name);
		dumped_anims.insert(name);
		return true;
	}
}
