#include <std_include.hpp>
#include "game_files.hpp"

#include <shared_mutex>
#include <utils/io.hpp>

namespace zonetool::game_files
{
	namespace
	{
		std::unique_ptr<source> current_source;
		std::atomic<std::uint64_t> g_source_generation{1};

		std::mutex g_memory_capture_mutex;
		std::atomic<bool> g_memory_capture_active{false};
		std::size_t g_memory_capture_budget = 0;
		std::size_t g_memory_capture_used = 0;
		std::unordered_map<std::string, std::string> g_memory_capture_files;

		std::filesystem::path g_passthrough_xpak_folder;

		std::string normalize_mem_key(std::string name)
		{
			std::ranges::replace(name, '/', '\\');
			std::ranges::transform(name, name.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return name;
		}

		bool has_extension(const std::filesystem::path& path, const std::string_view extension)
		{
			return path.extension() == extension;
		}

		struct handle_cache
		{
			std::shared_mutex mutex;
			std::unordered_map<std::wstring, HANDLE> handles;

			~handle_cache()
			{
				this->clear();
			}

			void clear()
			{
				std::unique_lock lock(this->mutex);
				for (const auto& [_, handle] : this->handles)
				{
					CloseHandle(handle);
				}
				this->handles.clear();
			}

			HANDLE get(const std::filesystem::path& path)
			{
				const auto key = path.wstring();
				{
					std::shared_lock lock(this->mutex);
					if (const auto it = this->handles.find(key); it != this->handles.end())
					{
						return it->second;
					}
				}

				const auto handle = CreateFileW(key.c_str(), GENERIC_READ,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
					FILE_ATTRIBUTE_NORMAL, nullptr);
				if (handle == INVALID_HANDLE_VALUE)
				{
					return INVALID_HANDLE_VALUE;
				}

				std::unique_lock lock(this->mutex);
				const auto [it, inserted] = this->handles.emplace(key, handle);
				if (!inserted)
				{
					CloseHandle(handle);
				}
				return it->second;
			}
		};

		handle_cache read_handles;

		bool read_disk(const std::filesystem::path& path, const std::uint64_t offset, const std::size_t size, void* buffer)
		{
			const auto handle = read_handles.get(path);
			if (handle == INVALID_HANDLE_VALUE)
			{
				return false;
			}

			auto* dst = static_cast<std::uint8_t*>(buffer);
			auto remaining = size;
			auto pos = offset;
			while (remaining > 0)
			{
				const auto chunk = static_cast<DWORD>(std::min<std::size_t>(remaining, 0x7FFFF000u));
				OVERLAPPED overlapped{};
				overlapped.Offset = static_cast<DWORD>(pos & 0xFFFFFFFFu);
				overlapped.OffsetHigh = static_cast<DWORD>(pos >> 32);

				DWORD bytes_read = 0;
				if (!ReadFile(handle, dst, chunk, &bytes_read, &overlapped) || bytes_read == 0)
				{
					return false;
				}

				dst += bytes_read;
				pos += bytes_read;
				remaining -= bytes_read;
			}

			return true;
		}

		class folder_source final : public source
		{
		public:
			explicit folder_source(std::filesystem::path folder)
				: folder_(std::move(folder))
			{
			}

			std::string description() const override
			{
				return this->folder_.string();
			}

			std::vector<std::string> list(const std::string_view extension) const override
			{
				const std::string ext_key(extension);
				{
					std::shared_lock lock(this->list_mutex_);
					if (const auto it = this->list_cache_.find(ext_key); it != this->list_cache_.end())
					{
						return it->second;
					}
				}

				std::vector<std::string> names;
				std::error_code ec;
				if (!std::filesystem::is_directory(this->folder_, ec))
				{
					return names;
				}

				for (const auto& entry : std::filesystem::recursive_directory_iterator(this->folder_, ec))
				{
					if (entry.is_regular_file(ec) && has_extension(entry.path(), extension))
					{
						names.emplace_back(entry.path().lexically_relative(this->folder_).string());
					}
				}

				std::unique_lock lock(this->list_mutex_);
				this->list_cache_.emplace(ext_key, names);
				return names;
			}

			bool exists(const std::string& name) const override
			{
				return std::filesystem::is_regular_file(this->folder_ / name);
			}

			std::filesystem::path path(const std::string& name) const override
			{
				return this->folder_ / name;
			}

			bool read(const std::string& name, std::string& data) const override
			{
				return utils::io::read_file((this->folder_ / name).string(), &data);
			}

			bool read(const std::string& name, const std::uint64_t offset, const std::size_t size, void* buffer) const override
			{
				return read_disk(this->folder_ / name, offset, size, buffer);
			}

		private:
			std::filesystem::path folder_;
			mutable std::shared_mutex list_mutex_;
			mutable std::unordered_map<std::string, std::vector<std::string>> list_cache_;
		};

		class memory_overlay_source final : public source
		{
		public:
			memory_overlay_source(std::unique_ptr<source> base, std::unordered_map<std::string, std::string> files)
				: base_(std::move(base))
			{
				for (auto& [k, v] : files)
				{
					this->files_.emplace(normalize_mem_key(k), std::move(v));
				}
			}

			std::string description() const override
			{
				return this->base_ ? this->base_->description() : "memory";
			}

			std::vector<std::string> list(const std::string_view extension) const override
			{
				auto names = this->base_ ? this->base_->list(extension) : std::vector<std::string>{};
				for (const auto& [name, _] : this->files_)
				{
					if (has_extension(name, extension))
					{
						names.emplace_back(name);
					}
				}
				return names;
			}

			bool exists(const std::string& name) const override
			{
				const auto key = normalize_mem_key(name);
				if (this->files_.contains(key))
				{
					return true;
				}
				return this->base_ && this->base_->exists(name);
			}

			std::filesystem::path path(const std::string& name) const override
			{
				if (this->files_.contains(normalize_mem_key(name)))
				{
					return std::filesystem::path(name);
				}
				return this->base_ ? this->base_->path(name) : std::filesystem::path(name);
			}

			bool read(const std::string& name, std::string& data) const override
			{
				const auto key = normalize_mem_key(name);
				if (const auto it = this->files_.find(key); it != this->files_.end())
				{
					data = it->second;
					return true;
				}
				return this->base_ && this->base_->read(name, data);
			}

			bool read(const std::string& name, const std::uint64_t offset, const std::size_t size, void* buffer) const override
			{
				const auto key = normalize_mem_key(name);
				if (const auto it = this->files_.find(key); it != this->files_.end())
				{
					if (offset > it->second.size() || size > it->second.size() - offset)
					{
						return false;
					}
					std::memcpy(buffer, it->second.data() + offset, size);
					return true;
				}
				return this->base_ && this->base_->read(name, offset, size, buffer);
			}

		private:
			std::unique_ptr<source> base_;
			std::unordered_map<std::string, std::string> files_;
		};
	}

	namespace
	{
		std::filesystem::path usermaps_folder = "usermaps";

		std::optional<std::filesystem::path> find_usermap_zone(const std::filesystem::path& file_name)
		{
			const auto& usermaps = usermaps_folder;
			std::error_code error;
			if (!std::filesystem::is_directory(usermaps, error))
			{
				return {};
			}

			auto map = file_name.stem().string();
			constexpr std::string_view load_suffix = "_load";
			if (map.ends_with(load_suffix))
			{
				map.resize(map.size() - load_suffix.size());
			}

			if (const auto direct = usermaps / map / file_name; std::filesystem::is_regular_file(direct, error))
			{
				return std::filesystem::absolute(direct);
			}

			for (const auto& folder : std::filesystem::directory_iterator(usermaps, error))
			{
				if (const auto path = folder.path() / file_name; folder.is_directory(error) && std::filesystem::is_regular_file(path, error))
				{
					return std::filesystem::absolute(path);
				}
			}

			return {};
		}
	}

	std::unique_ptr<source> open_folder(const std::filesystem::path& folder)
	{
		return std::make_unique<folder_source>(folder);
	}

	std::unique_ptr<source> open_memory_overlay(std::unique_ptr<source> base, std::unordered_map<std::string, std::string> files)
	{
		return std::make_unique<memory_overlay_source>(std::move(base), std::move(files));
	}

	void set_usermaps_folder(const std::filesystem::path& folder)
	{
		usermaps_folder = folder;
	}

	namespace
	{
		std::shared_mutex zone_index_mutex;
		std::uint64_t zone_index_gen = 0;
		std::unordered_map<std::string, std::filesystem::path> zone_index;

		void rebuild_zone_index_locked(const std::uint64_t gen)
		{
			zone_index.clear();
			for (const auto& entry : get().list(".ff"))
			{
				auto key = std::filesystem::path(entry).filename().string();
				std::ranges::transform(key, key.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
				zone_index.try_emplace(std::move(key), get().path(entry));
			}
			zone_index_gen = gen;
		}
	}

	void set(std::unique_ptr<source> source)
	{
		read_handles.clear();
		current_source = std::move(source);
		g_source_generation.fetch_add(1, std::memory_order_acq_rel);
	}

	std::unique_ptr<source> exchange(std::unique_ptr<source> source)
	{
		read_handles.clear();
		auto prev = std::exchange(current_source, std::move(source));
		g_source_generation.fetch_add(1, std::memory_order_acq_rel);
		return prev;
	}

	std::uint64_t source_generation() noexcept
	{
		return g_source_generation.load(std::memory_order_acquire);
	}

	void begin_memory_capture(const std::size_t max_bytes)
	{
		std::lock_guard lock(g_memory_capture_mutex);
		g_memory_capture_files.clear();
		g_memory_capture_budget = max_bytes;
		g_memory_capture_used = 0;
		g_memory_capture_active.store(true, std::memory_order_release);
	}

	bool is_memory_capture_active() noexcept
	{
		return g_memory_capture_active.load(std::memory_order_acquire);
	}

	bool capture_memory_file(const std::filesystem::path& path, const void* data, const std::size_t size)
	{
		if (!g_memory_capture_active.load(std::memory_order_acquire))
		{
			return false;
		}

		std::lock_guard lock(g_memory_capture_mutex);
		if (!g_memory_capture_active.load(std::memory_order_relaxed))
		{
			return false;
		}

		if (size > g_memory_capture_budget || g_memory_capture_used > g_memory_capture_budget - size)
		{
			return false;
		}

		const auto key = normalize_mem_key(path.filename().string());
		g_memory_capture_files[key].assign(static_cast<const char*>(data), size);
		g_memory_capture_used += size;
		return true;
	}

	std::unordered_map<std::string, std::string> end_memory_capture()
	{
		std::lock_guard lock(g_memory_capture_mutex);
		g_memory_capture_active.store(false, std::memory_order_release);
		g_memory_capture_budget = 0;
		g_memory_capture_used = 0;
		return std::exchange(g_memory_capture_files, {});
	}

	void set_passthrough_xpak_folder(const std::filesystem::path& folder)
	{
		g_passthrough_xpak_folder = folder;
	}

	const std::filesystem::path& get_passthrough_xpak_folder()
	{
		return g_passthrough_xpak_folder;
	}

	const source& get()
	{
		if (!current_source)
		{
			current_source = open_folder("zone");
		}

		return *current_source;
	}

	std::vector<std::filesystem::path> list_zones()
	{
		std::vector<std::filesystem::path> zones;
		for (const auto& name : get().list(".ff"))
		{
			zones.emplace_back(get().path(name));
		}

		return zones;
	}

	std::optional<std::filesystem::path> find_zone(const std::string_view name)
	{
		const auto file_name = std::filesystem::path(name).replace_extension(".ff");
		if (get().exists(file_name.string()))
		{
			return get().path(file_name.string());
		}

		const auto gen = source_generation();
		auto key = file_name.filename().string();
		std::ranges::transform(key, key.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
		{
			std::shared_lock lock(zone_index_mutex);
			if (zone_index_gen == gen)
			{
				if (const auto it = zone_index.find(key); it != zone_index.end())
				{
					return it->second;
				}
			}
			else
			{
				lock.unlock();
				std::unique_lock wlock(zone_index_mutex);
				if (zone_index_gen != gen)
				{
					rebuild_zone_index_locked(gen);
				}
				if (const auto it = zone_index.find(key); it != zone_index.end())
				{
					return it->second;
				}
			}
		}

		if (const auto usermap = find_usermap_zone(file_name))
		{
			return usermap;
		}

		if (std::filesystem::is_regular_file(file_name))
		{
			return std::filesystem::absolute(file_name);
		}

		return {};
	}

	bool read(const std::filesystem::path& path, std::string& data)
	{
		if (!path.is_absolute() && get().read(path.string(), data))
		{
			return true;
		}

		return utils::io::read_file(path.string(), &data);
	}

	bool read(const std::filesystem::path& path, const std::uint64_t offset, const std::size_t size, void* buffer)
	{
		if (!path.is_absolute() && get().read(path.string(), offset, size, buffer))
		{
			return true;
		}

		return read_disk(path, offset, size, buffer);
	}
}
