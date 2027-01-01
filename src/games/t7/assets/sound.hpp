#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class sound_bank
	{
	public:
		static constexpr std::size_t alignment = 15;

		static void read(auto& reader, SndBank* asset);
	};
}
