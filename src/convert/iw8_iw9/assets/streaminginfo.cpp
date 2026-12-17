#include <std_include.hpp>

#include "../include.hpp"
#include "streaminginfo.hpp"

namespace zonetool::iw8::converter::iw9::streaminginfo
{
	namespace
	{
		namespace target = zonetool::iw9;

		void convert_flag_set(const StreamingInfo* asset, target::AlwaysloadedFlagSet& set, utils::memory::allocator& allocator)
		{
			const auto& source = asset->alwaysloadedFlagSet;
			set.modelSurfCount = source.modelSurfCount;
			set.modelSurfs = source.modelSurfCount ? allocator.allocate_array<target::XModelSurfs*>(source.modelSurfCount) : nullptr;
			for (auto i = 0u; i < source.modelSurfCount; i++)
			{
				if (source.modelSurfs[i])
				{
					set.modelSurfs[i] = allocator.allocate<target::XModelSurfs>();
					set.modelSurfs[i]->name = target::xhash_named(source.modelSurfs[i]->name);
				}
			}

			if (source.globalFlags.imageCount || source.modelCount)
			{
				ZONETOOL_WARNING("streaminginfo \"%s\": %u always loaded images and %u per model flag sets are dropped, the IW9 image flag bits are not mapped",
					asset->name, source.globalFlags.imageCount, source.modelCount);
			}
		}

		target::TransientInfo* convert_transient_info(const StreamingInfo* asset, utils::memory::allocator& allocator)
		{
			if (!asset->transientInfo)
			{
				return nullptr;
			}

			// external IW8 transient .ff files are merged inline into the target zone; registering them in StreamingInfo causes IW9 (0x4de7ef0 -> 0x3015db0)
			return allocator.allocate<target::TransientInfo>();
		}
	}

	zonetool::iw9::StreamingInfo* convert(StreamingInfo* asset, utils::memory::allocator& allocator)
	{
		const auto converted = allocator.allocate<target::StreamingInfo>();
		converted->name = target::xhash_named(map_name(asset->name));
		convert_flag_set(asset, converted->alwaysloadedFlagSet, allocator);
		converted->transientInfo = convert_transient_info(asset, allocator);
		return converted;
	}

	void dump(StreamingInfo* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		zonetool::iw9::streaming_info::dump(converted);
		add_csv_row("streaminginfo", map_name(asset->name));
	}
}
