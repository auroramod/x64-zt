#pragma once

#include <iw8/iw8.hpp>

#include <io/game_files.hpp>

namespace zonetool::iw8::converter::backport
{
	void add_csv_row(std::string_view type, std::string_view name);
	void remove_csv_row(std::string_view type, std::string_view name);
	void rename_csv_row(std::string_view type, std::string_view from, std::string_view to);
	const std::filesystem::path& target_folder();
	std::unique_ptr<game_files::source> open_target_files();
	void for_each_zone_asset(const std::string& zone_name, XAssetType type, const std::function<void(void*)>& callback);
}
