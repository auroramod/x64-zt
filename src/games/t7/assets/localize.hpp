#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class localize
	{
	public:
		static void read(auto& reader, LocalizeEntry* asset);
	};
}
