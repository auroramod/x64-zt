#pragma once

#include <iw6/iw6.hpp>

namespace zonetool::iw5::converter::iw6::stock_names
{
	void set_iw6_folder(const std::filesystem::path& folder);
	const char* get_unique_name(zonetool::iw6::XAssetType type, const char* name, utils::memory::allocator& allocator);
}
