#include <std_include.hpp>

#include "../include.hpp"
#include "mayhem.hpp"
#include "xmodel.hpp"

namespace zonetool::jup::converter::t10::mayhem
{
	namespace target = zonetool::t10;

	namespace
	{
		target::XAnimTypedNotify* convert_notifies(const MayhemAnim& anim, utils::memory::allocator& allocator)
		{
			if (!anim.notify || !anim.notifyCount)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::XAnimTypedNotify>(anim.notifyCount);
			for (auto i = 0u; i < anim.notifyCount; i++)
			{
				const auto& source = anim.notify[i];
				auto& notify = result[i];
				notify.name = source.name;
				notify.time = source.time;
				if (!source.params || !source.paramCount)
				{
					continue;
				}

				notify.paramCount = static_cast<unsigned char>(source.paramCount);
				notify.params = allocator.allocate_array<target::XAnimTypedNotifyParam>(source.paramCount);
				for (auto j = 0u; j < source.paramCount; j++)
				{
					notify.params[j].type = source.params[j].type;
					notify.params[j].value = source.params[j].value;
				}
			}

			return result;
		}

		target::MayhemAnim* convert_anims(const MayhemData* asset, utils::memory::allocator& allocator)
		{
			if (!asset->anims || !asset->numAnims)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::MayhemAnim>(asset->numAnims);
			for (auto i = 0u; i < asset->numAnims; i++)
			{
				const auto& source = asset->anims[i];
				auto& anim = result[i];
				anim.frames.splineCompressedFrames = reinterpret_cast<target::MayhemAnimFramesSplineCompressed*>(source.frames.splineCompressedFrames);
				anim.numBones = source.numBones;
				anim.numFrames = source.numFrames;
				anim.framerate = source.framerate;
				anim.frequency = source.frequency;
				anim.notifyCount = source.notifyCount;
				anim.dataChannelCount = source.dataChannelCount;
				anim.isLooping = source.isLooping;
				anim.isSplineCompressed = source.isSplineCompressed;
				anim.quantizeQuats = source.quantizeQuats;
				anim.quantizeTrans = source.quantizeTrans;
				anim.quantizeChannels = source.quantizeChannels;
				anim.notify = convert_notifies(source, allocator);
				anim.dataChannels.splineCompressedKeys = reinterpret_cast<target::MayhemDataKeysSplineCompressed*>(source.dataChannels.splineCompressedKeys);
			}

			return result;
		}
	}

	void dump(const MayhemData* asset)
	{
		utils::memory::allocator allocator;
		target::MayhemData converted{};
		converted.name.value = asset->name.value;
		converted.preModel = asset->preModel ? xmodel::reference(asset->preModel, allocator) : nullptr;
		converted.postModel = asset->postModel ? xmodel::reference(asset->postModel, allocator) : nullptr;
		converted.numModels = asset->numModels;
		if (asset->models && asset->numModels)
		{
			converted.models = allocator.allocate_array<target::MayhemModel>(asset->numModels);
			for (auto i = 0u; i < asset->numModels; i++)
			{
				converted.models[i].model = asset->models[i].model ? xmodel::reference(asset->models[i].model, allocator) : nullptr;
			}
		}

		converted.numAnims = asset->numAnims;
		converted.anims = convert_anims(asset, allocator);
		converted.numObjects = asset->numObjects;
		converted.objects = reinterpret_cast<target::MayhemObject*>(asset->objects);
		converted.length = asset->length;

		target::mayhem::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_MAYHEM), target::get_asset_name(target::ASSET_TYPE_MAYHEM, &converted));
	}
}
