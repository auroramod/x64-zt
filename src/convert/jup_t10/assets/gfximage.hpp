#pragma once

#include <DirectXTex.h>

namespace zonetool::jup::converter::t10::gfximage
{
	using stream_reader = std::function<std::optional<std::string>(std::uint64_t key)>;

	std::optional<zonetool::t10::GfxPixelFormat> convert_format(unsigned char format);
	void trim_to_present_streams(zonetool::t10::GfxImage& image, const std::string& name, const stream_reader& read);
	void dump(GfxImage* asset);
	std::optional<DirectX::ScratchImage> decode_mask(const GfxImage* asset, std::size_t max_size);
	std::uint64_t get_channel_name(std::uint64_t image, unsigned int channel);
	bool dump_channel(const GfxImage* asset, unsigned int channel);
	void dump_white_channel(std::uint64_t name);
	bool is_dumped(std::uint64_t name);
	void add_streamed_image(const zonetool::t10::GfxImage& image);
	std::set<std::uint64_t> get_streamed_images();
	void reset();
}
