#pragma once

#include <iw8/iw8.hpp>
#include <h1/h1.hpp>

namespace zonetool::iw8::converter::h1
{
	namespace target = zonetool::h1;

	void add_csv_row(std::string_view type, std::string_view name, bool referenced = false);
	bool mark_dumped(XAssetType type, std::string_view name);
}
