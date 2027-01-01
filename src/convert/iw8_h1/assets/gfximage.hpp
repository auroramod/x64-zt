#pragma once
#include "../include.hpp"

namespace zonetool::iw8::converter::h1::gfximage
{
	bool is_srgb(const GfxImage* handle);
	std::string dump(const GfxImage* handle);
}
