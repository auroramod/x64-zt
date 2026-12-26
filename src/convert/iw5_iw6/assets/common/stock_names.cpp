#include <std_include.hpp>
#include "../../include.hpp"

#include <iw6/zone/loader.hpp>

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6::stock_names
{
	namespace
	{
		std::filesystem::path iw6_folder;

		std::string get_key(const zonetool::iw6::XAssetType type, const char* name)
		{
			return std::format("{},{}", static_cast<std::int32_t>(type), utils::string::to_lower(name));
		}

		void add_zone_names(std::unordered_set<std::string>& names, const std::filesystem::path& path)
		{
			const auto database = db_create();
			db_scope _(*database);

			const auto zone = zonetool::iw6::load_zone(path);
			for (const auto& asset : zone->assets)
			{
				if (!asset.referenced && (asset.type == zonetool::iw6::ASSET_TYPE_IMAGE || asset.type == zonetool::iw6::ASSET_TYPE_MATERIAL
					|| asset.type == zonetool::iw6::ASSET_TYPE_XMODEL))
				{
					names.insert(get_key(asset.type, zonetool::iw6::get_asset_name(asset.type, asset.header)));
				}
			}
		}

		std::unordered_set<std::string> read_names()
		{
			std::unordered_set<std::string> names;
			for (const std::string zone : {"code_post_gfx_mp", "code_nvidia_mp", "common_core_mp", "common_core_dlc_updated_mp", "common_mp",
				"common_bots_mp", "common_bots_fireteam_mp"})
			{
				for (const auto& name : {zone, "patch_" + zone})
				{
					const auto path = iw6_folder / "zone" / (name + ".ff");
					if (std::filesystem::exists(path))
					{
						add_zone_names(names, path);
					}
				}
			}

			if (names.empty())
			{
				ZONETOOL_WARNING("IW6 folder \"%s\" has no common zones, assets keep names that IW6 also uses, set -target_path",
					iw6_folder.string().data());
			}

			return names;
		}
	}

	void set_iw6_folder(const std::filesystem::path& folder)
	{
		iw6_folder = folder;
	}

	const char* get_unique_name(const zonetool::iw6::XAssetType type, const char* name, utils::memory::allocator& allocator)
	{
		static const auto names = read_names();
		if (!name || !names.contains(get_key(type, name)))
		{
			return name;
		}

		return allocator.duplicate_string(name + get_game_suffix()); // stock data replaces it (0x140322F70)
	}
}
