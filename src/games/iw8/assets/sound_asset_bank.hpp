#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8::sound_asset_bank
{
	bool has_opus(const char* data, std::size_t size);
	void convert_opus(const SndBank& bank);
}
