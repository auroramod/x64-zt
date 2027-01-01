#include <std_include.hpp>
#include "probe.hpp"

namespace zonetool::t7::converter::iw7::probe
{
	bool readable(const void* ptr, [[maybe_unused]] const std::size_t size)
	{
		return ptr != nullptr;
	}

	const char* name(const char* text)
	{
		if (!text)
		{
			return nullptr;
		}

		for (auto i = 0; i < 256; i++)
		{
			if (!text[i])
			{
				return i ? text : nullptr;
			}

			if (text[i] < 0x20 || text[i] > 0x7E)
			{
				return nullptr;
			}
		}

		return nullptr;
	}

	const char* terminated(const char* text)
	{
		if (!text)
		{
			return nullptr;
		}

		for (auto i = 0; i < 256; i++)
		{
			if (!text[i])
			{
				return i ? text : nullptr;
			}
		}

		return nullptr;
	}
}
