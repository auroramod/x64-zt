#pragma once

#include "audio.hpp"

namespace zonetool::mp3
{
	std::optional<audio::wav_file> decode(std::string_view data);
}
