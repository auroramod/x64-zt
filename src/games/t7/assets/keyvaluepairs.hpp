#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class key_value_pairs
	{
	public:
		static void read(auto& reader, KeyValuePairs* asset);
	};

	class bg_cache
	{
	public:
		static void read(auto& reader, BGCache* asset);
	};
}
