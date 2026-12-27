#include <std_include.hpp>
#include "map_route.hpp"
#include "game_registry.hpp"

#include <zone/csv_generator.hpp>
#include <zone/final_target.hpp>
#include <game_mode.hpp>
#include <io/filesystem.hpp>

namespace zonetool::cli
{
	namespace
	{
		void load_target_assets(const game& target, const std::filesystem::path& zone_folder)
		{
			auto source = game_files::exchange(game_files::open_folder(zone_folder));
			const auto _ = gsl::finally([&]
			{
				game_files::set(std::move(source));
			});

			for (const std::string zone : {"code_pre_gfx_mp", "code_post_gfx_mp", "ui_mp", "common_core_mp", "common_mp", "common_depot_mp",
				"common_bots_mp", "common_wet_mp"})
			{
				for (const auto& name : {zone, "patch_" + zone})
				{
					if (const auto path = zone_folder / (name + ".ff"); std::filesystem::exists(path))
					{
						final_target::add_assets(target.list_zone(zone_folder, path));
					}
				}
			}

			if (!final_target::is_active())
			{
				throw std::runtime_error(std::format("no {} common zones in {}, set -target_path", target.name, zone_folder.string()));
			}
		}

		void build_stage_zone(const game& stage, const std::filesystem::path& zone_folder, const std::string& map)
		{
			std::filesystem::create_directories("zonetool");
			std::filesystem::create_directories("zone_source");
			std::filesystem::rename(std::filesystem::path("dump") / map, std::filesystem::path("zonetool") / map);

			csv_generator::generate_map_csv(map, stage.token_name, false, ::game::get_mode_from_string(std::string(stage.name)));
			stage.build_zone(zone_folder, map);
		}
	}

	std::optional<map_route> find_map_route(const std::string_view source, const std::string_view target)
	{
		if (source != "iw5" || target != "h1")
		{
			return {};
		}

		const map_route route{find_game("iw6"), find_game(target), find_converter(source, "iw6"), find_converter("iw6", target)};
		return route.stage && route.target && route.to_stage && route.to_target ? std::optional(route) : std::nullopt;
	}

	void dump_map(const settings& settings, const map_route& route, const std::string& map, const std::filesystem::path& zone_path)
	{
		const auto output_folder = std::filesystem::current_path();
		const auto work_folder = std::filesystem::temp_directory_path() / std::format("zonetool_{}_{}", map, GetCurrentProcessId());
		const auto stage_zone_folder = work_folder / "zone";
		const auto source_zone_folder = std::filesystem::absolute(settings.zone_folder());
		const auto source_zone = std::filesystem::absolute(zone_path);

		auto source_files = game_files::exchange(game_files::open_folder(source_zone_folder));
		const auto _ = gsl::finally([&]
		{
			std::error_code error;
			std::filesystem::current_path(output_folder, error);
			game_files::set(std::move(source_files));
			filesystem::set_cache_root(settings.cache_path.value_or(""));
			final_target::clear();
			std::filesystem::remove_all(work_folder, error);
		});

		load_target_assets(*route.target, std::filesystem::absolute(settings.game_folder(*route.target)) / "zone");

		std::filesystem::create_directories(stage_zone_folder);
		std::filesystem::current_path(work_folder);
		filesystem::set_cache_root(work_folder / "cache");

		std::cout << std::format("step 1 of 3: {} -> {}\n", settings.game->name, route.stage->name);
		settings.game->dump_zone(source_zone_folder, source_zone, route.to_stage);

		std::cout << std::format("step 2 of 3: {} zone\n", route.stage->name);
		build_stage_zone(*route.stage, stage_zone_folder, map);

		std::cout << std::format("step 3 of 3: {} -> {}\n", route.stage->name, route.target->name);
		std::filesystem::current_path(output_folder);
		game_files::set(game_files::open_folder(stage_zone_folder));
		route.stage->dump_map(stage_zone_folder, map, route.to_target, false);
	}
}
