#include <std_include.hpp>

#include "../include.hpp"
#include "streaminginfo.hpp"
#include "gfximage.hpp"
#include "xanim.hpp"

namespace zonetool::jup::converter::t10::streaminginfo
{
	namespace
	{
		namespace target = zonetool::t10;

		StreamingInfo* pending_info{};

		std::uint16_t convert_image_flags(const std::uint8_t flags)
		{
			std::uint16_t result{};
			for (auto level = 0; level < 8; level++)
			{
				if (flags & (1 << level))
				{
					result |= static_cast<std::uint16_t>((level == 7 ? 3 : 2) << (level * 2)); // TODO: hint (stock T10 flag pattern)
				}
			}
			return result;
		}

		void add_image_flags(const AlwaysloadedFlagSet& set, std::map<std::uint64_t, std::uint8_t>& flags)
		{
			const auto source = reinterpret_cast<const std::uint8_t*>(set.imageFlags);
			for (auto i = 0u; set.images && source && i < set.imageCount; i++)
			{
				if (set.images[i] && gfximage::is_dumped(set.images[i]->name.value))
				{
					flags[bare_hash(set.images[i]->name.value)] |= source[i];
				}
			}
		}

		target::AlwaysloadedTypedAssets convert_animations(const AlwaysloadedTypedAssets& source, utils::memory::allocator& allocator)
		{
			target::AlwaysloadedTypedAssets result{};
			result.type = target::ASSET_TYPE_XANIMPARTS;
			result.assets = allocator.allocate_array<void*>(source.count);
			for (auto i = 0u; i < source.count; i++)
			{
				const auto* animation = static_cast<const XAnimParts*>(source.assets[i]);
				if (animation && xanim::is_supported(animation))
				{
					result.assets[result.count++] = name_reference<target::XAnimParts>(animation->name.value, allocator);
				}
			}
			return result;
		}

		void convert_flag_set(const AlwaysloadedFlagSet& set, target::AlwaysloadedFlagSet& converted,
			std::map<std::uint64_t, std::uint8_t> shared_flags, const std::string& name, utils::memory::allocator& allocator)
		{
			const auto source_flags = reinterpret_cast<const std::uint8_t*>(set.imageFlags);
			std::vector<target::GfxImage*> images;
			std::vector<std::uint16_t> flags;
			for (auto i = 0u; set.images && i < set.imageCount; i++)
			{
				auto image_flags = source_flags ? source_flags[i] : std::uint8_t{};
				if (set.images[i])
				{
					if (const auto shared = shared_flags.find(bare_hash(set.images[i]->name.value)); shared != shared_flags.end())
					{
						image_flags |= shared->second;
						shared_flags.erase(shared);
					}
				}

				images.emplace_back(set.images[i] ? name_reference<target::GfxImage>(set.images[i]->name.value, allocator) : nullptr);
				flags.emplace_back(convert_image_flags(image_flags));
			}

			for (const auto& [image, image_flags] : shared_flags)
			{
				images.emplace_back(name_reference<target::GfxImage>(image, allocator));
				flags.emplace_back(convert_image_flags(image_flags));
			}

			converted.imageCount = static_cast<unsigned int>(images.size());
			for (auto i = set.imageCount; set.images && i < set.imageCount + set.unknown2C; i++)
			{
				if (set.images[i] && !shared_flags.contains(bare_hash(set.images[i]->name.value)))
				{
					images.emplace_back(name_reference<target::GfxImage>(set.images[i]->name.value, allocator));
				}
			}

			converted.unknown24 = static_cast<unsigned int>(images.size()) - converted.imageCount;
			converted.unknown20 = 1;
			if (!images.empty())
			{
				converted.images = allocator.allocate_array<target::GfxImage*>(images.size());
				std::ranges::copy(images, converted.images);
			}

			if (!flags.empty())
			{
				converted.imageFlags = allocator.allocate_array<unsigned int>((16 * flags.size() + 31) >> 5);
				std::ranges::copy(flags, reinterpret_cast<std::uint16_t*>(converted.imageFlags));
			}

			std::vector<target::AlwaysloadedTypedAssets> typed;
			if (set.modelSurfs && set.modelSurfCount)
			{
				auto& entry = typed.emplace_back();
				entry.type = target::ASSET_TYPE_XMODEL_SURFS;
				entry.count = set.modelSurfCount;
				entry.assets = allocator.allocate_array<void*>(set.modelSurfCount);
				for (auto i = 0u; i < set.modelSurfCount; i++)
				{
					if (set.modelSurfs[i])
					{
						entry.assets[i] = name_reference<target::XModelSurfs>(set.modelSurfs[i]->name.value, allocator);
					}
				}
			}

			for (auto i = 0u; set.typedAssets && i < set.typedAssetCount; i++)
			{
				if (set.typedAssets[i].type == ASSET_TYPE_XANIMPARTS)
				{
					typed.emplace_back(convert_animations(set.typedAssets[i], allocator));
					continue;
				}

				ZONETOOL_WARNING("streaminginfo \"%s\": %u alwaysloaded %s assets are not converted", name.data(), set.typedAssets[i].count,
					zonetool::jup::type_to_string(set.typedAssets[i].type));
			}

			converted.typedAssetCount = static_cast<unsigned int>(typed.size());
			if (!typed.empty())
			{
				converted.typedAssets = allocator.allocate_array<target::AlwaysloadedTypedAssets>(typed.size());
				std::memcpy(converted.typedAssets, typed.data(), typed.size() * sizeof(target::AlwaysloadedTypedAssets));
			}
		}

		target::TransientInfo* convert_transient_info(const TransientInfo* info, const std::string& name, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::TransientInfo>();
			result->unknownDC = 64; // TODO: hint (mp_t10_sm_blitz, one transient file)
			if (!info)
			{
				return result;
			}

			result->transientFileCount = info->transientFileCount;
			if (info->transientFiles && info->transientFileCount)
			{
				result->transientFiles = allocator.allocate_array<target::TransientFileReference>(info->transientFileCount);
				for (auto i = 0u; i < info->transientFileCount; i++)
				{
					result->transientFiles[i].name = info->transientFiles[i].name ? allocator.duplicate_string(info->transientFiles[i].name) : nullptr;
					std::memcpy(result->transientFiles[i].unknown8, &info->transientFiles[i].nameHash, sizeof(XHash));
				}
			}

			if (info->transientSets.count || info->forcedStubAssetCount || info->transientAssetCount || info->transientWorldGridTileMapCount
				|| info->transientCosts.transientCostCount)
			{
				ZONETOOL_WARNING("streaminginfo \"%s\": transient sets, costs, stub assets and world grid tiles are not converted", name.data());
			}

			return result;
		}
	}

	void dump(StreamingInfo* asset)
	{
		pending_info = asset;
	}

	void dump_pending()
	{
		const auto* asset = std::exchange(pending_info, nullptr);
		if (!asset)
		{
			return;
		}

		std::array<std::map<std::uint64_t, std::uint8_t>, std::size(StreamingInfo{}.alwaysloadedFlagSets)> shared_flags;
		visit_common_assets(ASSET_TYPE_STREAMING_INFO, [] { return false; }, [&](void* header)
		{
			for (auto i = 0u; i < shared_flags.size(); i++)
			{
				add_image_flags(static_cast<const StreamingInfo*>(header)->alwaysloadedFlagSets[i], shared_flags[i]);
			}
		});

		utils::memory::allocator allocator;
		const auto name = xhash_name(asset->name);
		const auto result = allocator.allocate<target::StreamingInfo>();
		result->name.value = asset->name.value;
		for (auto i = 0u; i < std::size(result->alwaysloadedFlagSets); i++)
		{
			convert_flag_set(asset->alwaysloadedFlagSets[i], result->alwaysloadedFlagSets[i], shared_flags[i], name, allocator);
		}

		result->transientInfo = convert_transient_info(asset->transientInfo, name, allocator);
		ZONETOOL_INFO("streaminginfo \"%s\": %u of %u alwaysloaded images come from shared zones", name.data(),
			result->alwaysloadedFlagSets[0].imageCount - asset->alwaysloadedFlagSets[0].imageCount, result->alwaysloadedFlagSets[0].imageCount);
		target::streaming_info::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_STREAMING_INFO), target::get_asset_name(target::ASSET_TYPE_STREAMING_INFO, result));
	}
}
