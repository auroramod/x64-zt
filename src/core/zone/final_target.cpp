#include <std_include.hpp>
#include "final_target.hpp"

#include <utils/string.hpp>

namespace zonetool::final_target
{
	namespace
	{
		std::unordered_set<std::string> assets;
	}

	void add_assets(const std::string& asset_csv)
	{
		for (const auto& row : utils::string::split(asset_csv, '\n'))
		{
			if (!row.contains(",,") && !row.contains(",$")) // $ is an engine image
			{
				assets.insert(utils::string::to_lower(row));
			}
		}
	}

	void clear()
	{
		assets.clear();
	}

	bool is_active()
	{
		return !assets.empty();
	}

	bool has_asset(const std::string& type, const std::string& name)
	{
		return assets.contains(utils::string::to_lower(type + "," + name));
	}
}
