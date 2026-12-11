#pragma once

namespace zonetool::t7::converter::iw7::probe
{
	bool readable(const void* ptr, std::size_t size);
	const char* name(const char* text);
	const char* terminated(const char* text);
}
