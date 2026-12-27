#pragma once

namespace zonetool::final_target
{
	void add_assets(const std::string& asset_csv);
	void clear();
	bool is_active();
	bool has_asset(const std::string& type, const std::string& name);
}
