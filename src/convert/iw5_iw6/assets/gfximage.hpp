#pragma once
#include "../include.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace gfximage
	{
		enum class pixel_type
		{
			copy,
			unorm8,
			unorm16,
			snorm,
			half_float,
			full_float,
		};

		struct channel_bits
		{
			std::uint8_t offset;
			std::uint8_t count;
		};

		struct pixel_layout
		{
			std::uint32_t source_format;
			DXGI_FORMAT target_format;
			pixel_type type;
			std::uint32_t block_dimension;
			std::uint32_t block_size;
			std::array<channel_bits, 4> channels;
		};

		struct source_image
		{
			const pixel_layout* layout;
			zonetool::iw6::MapType map_type;
			std::uint32_t width;
			std::uint32_t height;
			std::uint32_t depth;
			std::uint32_t face_count;
			std::uint32_t level_count;
			std::vector<std::uint8_t> pixels;
		};

		zonetool::iw6::GfxImage* convert(GfxImage* asset, utils::memory::allocator& allocator);
		void dump(GfxImage* asset);
	}
}
