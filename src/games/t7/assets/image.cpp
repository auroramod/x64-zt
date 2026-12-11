#include <std_include.hpp>
#include "image.hpp"

namespace zonetool::t7
{
	namespace
	{
		void read_pixels(auto& reader, GfxImage* asset)
		{
			if (asset->streaming)
			{
				reader.push_stream(XFILE_BLOCK_STREAMER);
				reader.read_array(asset->pixels, 0xFFFF, asset->totalSize);
			}
			else if (!asset->delayLoadPixels)
			{
				reader.push_stream(XFILE_BLOCK_PHYSICAL);
				reader.read_array(asset->pixels, 0xFF, asset->totalSize);
			}
			else
			{
				reader.push_stream(XFILE_BLOCK_DELAY_PHYSICAL);
				reader.read_array(asset->pixels, 0xFF, asset->category == 5 ? 0 : asset->totalSize);
			}

			reader.pop_stream();
		}
	}

	void gfx_image::read(auto& reader, GfxImage* asset)
	{
		reader.read_string(asset->name);
		read_pixels(reader, asset);

		reader.push_stream(XFILE_BLOCK_PHYSICAL);
		reader.read_array(asset->fallbackPixels, 0xFF, asset->fallbackSize);
		reader.pop_stream();
	}
}

namespace zonetool::t7
{
	template void gfx_image::read(zone_reader&, GfxImage*);
	template void gfx_image::read(zone_script_writer&, GfxImage*);
}
