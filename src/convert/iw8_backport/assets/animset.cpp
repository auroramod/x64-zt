#include <std_include.hpp>
#include "../include.hpp"
#include "animset.hpp"

#include <iw8/zone/loader.hpp>

#include <io/game_files.hpp>

namespace zonetool::iw8::converter::backport::animset
{
	namespace
	{
		std::set<std::string> pending_player_animsets;

		std::optional<std::string> find_owner_zone(const std::string& name)
		{
			std::optional<std::string> result;
			for (const auto& path : game_files::list_zones())
			{
				const auto zone = path.stem().string();
				if (name.ends_with("_" + zone) && (!result || zone.size() > result->size()))
				{
					result = zone;
				}
			}

			return result;
		}

		bool dump_from_zone(const std::string& name, const std::string& zone_name)
		{
			const auto path = game_files::find_zone(zone_name);
			if (!path)
			{
				return false;
			}

			const auto database = db_create();
			db_scope scope(*database);
			const auto zone = load_zone(*path);
			for (const auto& asset : zone->assets)
			{
				auto* animset = static_cast<Animset*>(asset.header);
				if (!asset.referenced && asset.type == ASSET_TYPE_AI_ANIM_SET && animset->name == name)
				{
					zonetool::iw8::animset::dump(animset);
					return true;
				}
			}

			return false;
		}
	}

	void dump(Animset* asset)
	{
		if (asset->mode != ASM_MODE_PLAYER)
		{
			zonetool::iw8::animset::dump(asset);
			return;
		}

		pending_player_animsets.insert(asset->name);
	}

	void dump_pending()
	{
		const auto names = std::exchange(pending_player_animsets, {});
		if (names.empty())
		{
			return;
		}

		auto previous_files = game_files::exchange(open_target_files());
		const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

		for (const auto& name : names)
		{
			const auto zone = find_owner_zone(name);
			if (!zone || !dump_from_zone(name, *zone))
			{
				ZONETOOL_ERROR("1.67 player aianimset \"%s\" has no IW8 1.20 asset of the same name", name.data());
				continue;
			}

			ZONETOOL_INFO("aianimset \"%s\" uses the IW8 1.20 asset of the same name from \"%s\"", name.data(), zone->data());
		}
	}
}
