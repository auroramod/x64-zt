#include <std_include.hpp>

#include "../include.hpp"
#include "streamed_data.hpp"

#include <game.hpp>
#include <iw9/xpak.hpp>
#include <jup/xpak.hpp>

#include <formats/archives/xpak.hpp>
#include <io/game_files.hpp>
#include <utils/io.hpp>

namespace zonetool::jup
{
	const game& definition();
}

namespace zonetool::iw9::converter::jup::streamed_data
{
	namespace
	{
		std::mutex jup_files_mutex;
		std::filesystem::path cached_jup_folder;
		std::unique_ptr<game_files::source> cached_jup_files;

		std::mutex written_keys_mutex;
		std::string written_keys_dump_path;
		std::unordered_set<std::uint64_t> written_keys;

		std::optional<std::string> read_jup(const std::uint64_t key)
		{
			const auto folder = jup_folder();
			if (folder.empty())
			{
				return {};
			}

			std::lock_guard lock(jup_files_mutex);
			if (!cached_jup_files || cached_jup_folder != folder)
			{
				cached_jup_files = zonetool::jup::definition().open_files(folder);
				cached_jup_folder = folder;
			}

			auto source_files = game_files::exchange(std::move(cached_jup_files));
			const auto _ = gsl::finally([&source_files] { cached_jup_files = game_files::exchange(std::move(source_files)); });
			return zonetool::jup::xpak::read(key);
		}
	}

	std::optional<std::string> read(const std::uint64_t key)
	{
		auto data = zonetool::iw9::xpak::read(key);
		return data ? data : read_jup(key);
	}

	void dump(const std::uint64_t key, const std::string_view data)
	{
		const auto dump_root = filesystem::get_dump_path();
		{
			std::lock_guard lock(written_keys_mutex);
			if (written_keys_dump_path != dump_root)
			{
				written_keys_dump_path = dump_root;
				written_keys.clear();
			}
			if (!written_keys.emplace(key).second)
			{
				return;
			}
		}

		const auto rel = zonetool::xpak::get_entry_name(key);
		const auto path = dump_root + rel;
		if (utils::io::file_exists(path) && utils::io::file_size(path) == data.size())
		{
			return;
		}

		if (const auto& passthrough = game_files::get_passthrough_xpak_folder(); !passthrough.empty())
		{
			const auto src = passthrough / rel;
			if (utils::io::file_exists(src.string()) && utils::io::file_size(src.string()) == data.size())
			{
				if (utils::io::hardlink_or_copy(src, path))
				{
					return;
				}
			}
		}

		if (!utils::io::write_file_bytes(path, data.data(), data.size()))
		{
			ZONETOOL_WARNING("Cannot write \"%s\"", path.data());
		}
	}

	bool dump_entry(const std::uint64_t key, const std::string& owner)
	{
		const auto dump_root = filesystem::get_dump_path();
		if (const auto& passthrough = game_files::get_passthrough_xpak_folder(); !passthrough.empty())
		{
			const auto rel = zonetool::xpak::get_entry_name(key);
			const auto src = passthrough / rel;
			if (utils::io::file_exists(src.string()))
			{
				const auto dst = dump_root + rel;
				bool need_link = false;
				{
					std::lock_guard lock(written_keys_mutex);
					if (written_keys_dump_path != dump_root)
					{
						written_keys_dump_path = dump_root;
						written_keys.clear();
					}
					need_link = written_keys.emplace(key).second;
				}
				if (!need_link || utils::io::hardlink_or_copy(src, dst))
				{
					return true;
				}
			}
		}

		const auto data = read(key);
		if (!data)
		{
			ZONETOOL_WARNING("%s: the streamed data %016llX is not found", owner.data(), key);
			return false;
		}

		dump(key, *data);
		return true;
	}
}
