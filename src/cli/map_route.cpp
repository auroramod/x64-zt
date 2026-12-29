#include <std_include.hpp>
#include "map_route.hpp"
#include "game_registry.hpp"

#include <zone/csv_generator.hpp>
#include <zone/final_target.hpp>
#include <game_mode.hpp>
#include <io/filesystem.hpp>
#include <io/game_files.hpp>
#include <log.hpp>
#include <timing.hpp>
#include <utils/flags.hpp>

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

			const auto dumped_csv = std::filesystem::path("zonetool") / map / (map + ".csv");
			const auto build_csv = std::filesystem::path("zone_source") / (map + ".csv");
			if (std::filesystem::is_regular_file(dumped_csv))
			{
				std::filesystem::rename(dumped_csv, build_csv);
			}
			else
			{
				csv_generator::generate_map_csv(map, stage.token_name, false, ::game::get_mode_from_string(std::string(stage.name)));
			}

			stage.build_zone(zone_folder, map);
		}

		std::size_t compute_chain_ram_budget()
		{
			if (utils::flags::has_flag("no_ram_chain"))
			{
				return 0;
			}

			MEMORYSTATUSEX status{};
			status.dwLength = sizeof(status);
			if (!GlobalMemoryStatusEx(&status))
			{
				return 0;
			}

			constexpr std::size_t min_free = 4ull * 1024 * 1024 * 1024;
			constexpr std::size_t max_budget = 6ull * 1024 * 1024 * 1024;
			if (status.ullAvailPhys < min_free)
			{
				return 0;
			}

			return std::min<std::size_t>(static_cast<std::size_t>(status.ullAvailPhys / 3), max_budget);
		}

		std::filesystem::path select_chain_scratch_root(const settings& settings, const std::string& zone_name)
		{
			const auto folder_name = std::format("zonetool_chain_{}_{}", zone_name, GetCurrentProcessId());
			if (settings.cache_path && !settings.cache_path->empty())
			{
				return std::filesystem::absolute(*settings.cache_path) / folder_name;
			}

			char env_cache[MAX_PATH]{};
			const auto env_size = GetEnvironmentVariableA("ZONETOOL_CACHE_PATH", env_cache, MAX_PATH);
			if (env_size > 0 && env_size < MAX_PATH)
			{
				return std::filesystem::absolute(std::string(env_cache, env_size)) / folder_name;
			}

			return std::filesystem::temp_directory_path() / folder_name;
		}
	}

	std::optional<map_route> find_map_route(const std::string_view source, const std::string_view target)
	{
		if (target != "h1")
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

	std::optional<chain_route> find_chain_route(const std::string_view source, const std::string_view target)
	{
		if (source.empty() || target.empty() || source == target)
		{
			return {};
		}

		if (find_converter(source, target))
		{
			return {};
		}

		const auto* target_game = find_game(target);
		const auto* source_game = find_game(source);
		if (!source_game || !target_game || !source_game->dump_zone)
		{
			return {};
		}

		struct bfs_node
		{
			std::string_view game_name;
		};

		std::queue<bfs_node> queue;
		std::unordered_map<std::string_view, const converter*> came_from;
		queue.push({source});
		came_from.emplace(source, nullptr);

		while (!queue.empty())
		{
			const auto cur = queue.front().game_name;
			queue.pop();

			for (const auto* conv : enabled_converters())
			{
				if (conv->source != cur || conv->source == conv->target)
				{
					continue;
				}

				if (came_from.contains(conv->target))
				{
					continue;
				}

				const auto* next_game = find_game(conv->target);
				if (!next_game)
				{
					continue;
				}

				if (conv->target != target && (!next_game->build_zone || !next_game->dump_zone))
				{
					continue;
				}

				came_from.emplace(conv->target, conv);
				if (conv->target == target)
				{
					chain_route result;
					for (auto node = target; node != source;)
					{
						const auto* edge = came_from.at(node);
						result.hops.push_back({find_game(edge->source), find_game(edge->target), edge});
						node = edge->source;
					}
					std::ranges::reverse(result.hops);
					return result;
				}

				queue.push({conv->target});
			}
		}

		return {};
	}

	void dump_chain(const settings& settings, const chain_route& route, const std::string& zone_name, const std::filesystem::path& zone_path)
	{
		const timing::scoped_timer total_timer("chain_port");

		std::string chain_desc(route.hops.front().source->name);
		for (const auto& hop : route.hops)
		{
			chain_desc += " -> ";
			chain_desc += hop.target->name;
		}

		std::vector<std::filesystem::path> hop_target_folders;
		hop_target_folders.reserve(route.hops.size());
		for (std::size_t i = 0; i < route.hops.size(); i++)
		{
			const auto is_final = (i + 1 == route.hops.size());
			hop_target_folders.push_back(std::filesystem::absolute(settings.game_folder(*route.hops[i].target, is_final)));
		}

		const auto output_folder = std::filesystem::current_path();
		const auto work_folder = select_chain_scratch_root(settings, zone_name);
		const auto total_steps = route.hops.size() * 2 - 1;
		const auto ram_budget = compute_chain_ram_budget();

		ZONETOOL_INFO("Chain porting \"%s\": %s (%zu steps, RAM overlay budget: %.1f GB)",
			zone_name.data(), chain_desc.data(), total_steps, static_cast<double>(ram_budget) / (1024.0 * 1024.0 * 1024.0));

		const auto initial_zone_folder = std::filesystem::absolute(settings.zone_folder());
		auto current_zone_folder = initial_zone_folder;
		auto current_zone_path = zone_path.is_absolute() ? zone_path : std::filesystem::absolute(zone_path);
		if (!std::filesystem::exists(current_zone_path))
		{
			current_zone_path = zone_path;
		}

		auto saved_source = game_files::exchange(settings.game->open_files
			? settings.game->open_files(settings.game_path)
			: game_files::open_folder(initial_zone_folder));

		std::filesystem::path prev_stage_dir;

		const auto cleanup = gsl::finally([&]
		{
			std::error_code error;
			std::filesystem::current_path(output_folder, error);
			game_files::set_passthrough_xpak_folder({});
			filesystem::set_output_folder({});
			filesystem::set_cache_game(std::string(settings.game->name));
			game_files::set(std::move(saved_source));
			std::filesystem::remove_all(work_folder, error);
		});

		std::filesystem::create_directories(work_folder);

		for (std::size_t i = 0; i < route.hops.size(); i++)
		{
			const auto& hop = route.hops[i];
			const auto& dst_folder = hop_target_folders[i];
			const auto is_last = (i + 1 == route.hops.size());
			const auto dump_step = i * 2 + 1;

			ZONETOOL_INFO("=== Chain step %zu/%zu: %s -> %s ===", dump_step, total_steps, hop.source->name.data(), hop.target->name.data());

			if (hop.conv->setup)
			{
				hop.conv->setup(dst_folder);
			}

			const auto stage_dir = work_folder / std::format("stage_{}_{}", i, hop.target->name);
			if (is_last)
			{
				std::filesystem::current_path(output_folder);
			}
			else
			{
				std::filesystem::create_directories(stage_dir);
				std::filesystem::current_path(stage_dir);
			}

			filesystem::set_cache_game(std::string(hop.source->name));
			hop.source->dump_zone(current_zone_folder, current_zone_path, hop.conv);

			game_files::set_passthrough_xpak_folder({});
			if (!prev_stage_dir.empty())
			{
				std::error_code ec;
				std::filesystem::remove_all(prev_stage_dir, ec);
				prev_stage_dir.clear();
			}

			if (is_last)
			{
				break;
			}

			const auto build_step = i * 2 + 2;
			ZONETOOL_INFO("=== Chain step %zu/%zu: building intermediate %s zone \"%s\" (uncompressed) ===",
				build_step, total_steps, hop.target->name.data(), zone_name.data());

			const auto stage_zone_dir = stage_dir / "zone";
			std::filesystem::create_directories(stage_zone_dir);

			filesystem::set_cache_game(std::string(hop.target->name));
			game_files::set(hop.target->open_files
				? hop.target->open_files(dst_folder)
				: game_files::open_folder(dst_folder / "zone"));

			std::unordered_map<std::string, std::string> captured_files;
			{
				utils::flags::scoped_flag uncompressed("uncompressed");
				utils::flags::scoped_flag skip_xpak("skip_xpak_pack");
				filesystem::set_output_folder(stage_zone_dir.string());
				const auto reset_out = gsl::finally([] { filesystem::set_output_folder({}); });

				if (ram_budget > 0)
				{
					game_files::begin_memory_capture(ram_budget);
				}

				const auto finish_capture = gsl::finally([&]
				{
					if (game_files::is_memory_capture_active())
					{
						captured_files = game_files::end_memory_capture();
					}
				});

				build_stage_zone(*hop.target, dst_folder / "zone", zone_name);
			}

			auto base_source = hop.target->open_files
				? hop.target->open_files(dst_folder)
				: game_files::open_folder(dst_folder / "zone");

			const auto ff_name = zone_name + ".ff";
			if (!captured_files.empty())
			{
				ZONETOOL_INFO("Intermediate %s zone \"%s\" kept in RAM overlay (0 disk writes)", hop.target->name.data(), zone_name.data());
				game_files::set(game_files::open_memory_overlay(std::move(base_source), std::move(captured_files)));
				current_zone_path = std::filesystem::path(ff_name);
			}
			else
			{
				game_files::set(std::move(base_source));
				current_zone_path = stage_zone_dir / ff_name;
			}

			current_zone_folder = dst_folder / "zone";
			game_files::set_passthrough_xpak_folder(stage_dir / "zonetool" / zone_name);
			prev_stage_dir = stage_dir;
		}

		ZONETOOL_INFO("Chain port \"%s\" (%s) finished in %.2fs -> %s",
			zone_name.data(), chain_desc.data(), total_timer.elapsed_seconds(), filesystem::get_dump_path().data());
	}
}
