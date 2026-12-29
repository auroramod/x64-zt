#pragma once

namespace zonetool::iw6::converter::iw7::gfximage
{
	zonetool::iw7::TextureSemantic convert_semantic(unsigned char semantic);
	std::optional<std::string> read_stream_pixels(const GfxImage* image, unsigned int stream);
	void dump(GfxImage* asset);
	void clear();
}
