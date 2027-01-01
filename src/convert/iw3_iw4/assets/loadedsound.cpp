#include <std_include.hpp>

#include "../include.hpp"
#include "loadedsound.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace loadedsound
	{
		zonetool::iw4::LoadedSound* convert(zonetool::iw3::LoadedSound* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::LoadedSound>();
			COPY_POINTER_RAW(name);
			COPY_VALUE(sound.info.format);
			new_asset->sound.info.data_ptr.value = asset->sound.info.data_ptr.value;
			COPY_VALUE(sound.info.data_len);
			COPY_VALUE(sound.info.rate);
			COPY_VALUE(sound.info.bits);
			COPY_VALUE(sound.info.channels);
			COPY_VALUE(sound.info.samples);
			COPY_VALUE(sound.info.block_size);
			new_asset->sound.info.initial_ptr.value = asset->sound.info.initial_ptr.value;
			new_asset->sound.data.value = asset->sound.data.value;
			return new_asset;
		}
	}
}
