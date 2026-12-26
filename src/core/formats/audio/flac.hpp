#pragma once

#include "audio.hpp"

namespace zonetool::flac
{
	std::optional<std::string> encode(const audio::wav_file& wav);
}
