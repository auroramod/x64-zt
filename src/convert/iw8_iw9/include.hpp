#pragma once

#include <iw8/iw8.hpp>
#include <iw9/iw9.hpp>

namespace zonetool::iw9
{
	struct loaded_zone;
}

namespace zonetool::iw8::converter::iw9
{
	std::unique_ptr<zonetool::iw9::loaded_zone> load_iw9_zone(const char* zone_name);
	void* find_zone_asset(const zonetool::iw9::loaded_zone& zone, zonetool::iw9::XAssetType type);
	void with_stock_ocean(const std::function<void(const zonetool::iw9::loaded_zone&)>& callback);
	void add_csv_row(std::string_view type, std::string_view name);
	void add_loading_asset(std::string_view type, std::string_view name);
	bool has_csv_row(std::string_view type, std::string_view name);
	std::string map_name(std::string_view bsp_name);
	const std::filesystem::path& iw9_folder();
}
