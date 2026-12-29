#include <std_include.hpp>
#include "game_files.hpp"

#include <shared_mutex>
#include <CascLib.h>

namespace zonetool::game_files
{
	namespace
	{
		class casc_source final : public source
		{
		public:
			explicit casc_source(const std::filesystem::path& game_path)
				: game_path_(game_path)
			{
				if (!CascOpenStorage(game_path.string().data(), 0, &this->storage_))
				{
					throw std::runtime_error(std::format("cannot open CASC storage in {} (error {})", game_path.string(), GetCascError()));
				}

				CASC_FIND_DATA data{};
				const auto find = CascFindFirstFile(this->storage_, "*", &data, nullptr);
				if (!find)
				{
					return;
				}

				do
				{
					if (data.bFileAvailable)
					{
						this->names_.emplace(data.szFileName);
					}
				} while (CascFindNextFile(find, &data));

				CascFindClose(find);
			}

			~casc_source() override
			{
				for (auto& [_, handle] : this->open_handles_)
				{
					if (handle)
					{
						CascCloseFile(handle);
					}
				}
				this->open_handles_.clear();
				CascCloseStorage(this->storage_);
			}

			std::string description() const override
			{
				return std::format("CASC storage {}", this->game_path_.string());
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
				for (const auto& name : this->names_)
				{
					if (name.size() >= extension.size() && std::string_view(name).ends_with(extension))
					{
						names.emplace_back(name);
					}
				}

				std::unique_lock lock(this->list_mutex_);
				this->list_cache_.emplace(ext_key, names);
				return names;
			}

			bool exists(const std::string& name) const override
			{
				return this->names_.contains(normalize(name));
			}

			std::filesystem::path path(const std::string& name) const override
			{
				return normalize(name);
			}

			bool read(const std::string& name, std::string& data) const override
			{
				std::lock_guard _(this->mutex_);

				const auto handle = this->get_handle_locked(normalize(name));
				if (!handle)
				{
					return false;
				}

				ULONGLONG size{};
				if (!CascGetFileSize64(handle, &size))
				{
					return false;
				}

				data.resize(static_cast<std::size_t>(size));
				return read_handle(handle, 0, data.size(), data.data());
			}

			bool read(const std::string& name, const std::uint64_t offset, const std::size_t size, void* buffer) const override
			{
				std::lock_guard _(this->mutex_);

				const auto handle = this->get_handle_locked(normalize(name));
				return handle && read_handle(handle, offset, size, buffer);
			}

		private:
			static bool read_handle(HANDLE handle, const std::uint64_t offset, const std::size_t size, void* buffer)
			{
				if (!CascSetFilePointer64(handle, static_cast<LONGLONG>(offset), nullptr, FILE_BEGIN))
				{
					return false;
				}

				constexpr std::size_t chunk_size = 0x10000000;
				auto* output = static_cast<std::uint8_t*>(buffer);
				for (std::size_t done = 0; done < size;)
				{
					const auto chunk = static_cast<DWORD>(std::min(chunk_size, size - done));
					DWORD bytes_read{};
					if (!CascReadFile(handle, output + done, chunk, &bytes_read) || bytes_read != chunk)
					{
						return false;
					}

					done += bytes_read;
				}

				return true;
			}

			HANDLE get_handle_locked(const std::string& normalized) const
			{
				if (const auto it = this->open_handles_.find(normalized); it != this->open_handles_.end())
				{
					return it->second;
				}

				HANDLE handle{};
				if (!CascOpenFile(this->storage_, normalized.data(), 0, CASC_OPEN_BY_NAME, &handle) || !handle)
				{
					return nullptr;
				}

				if (this->open_handles_.size() >= 64)
				{
					const auto evict = this->open_handles_.begin();
					if (evict->second)
					{
						CascCloseFile(evict->second);
					}
					this->open_handles_.erase(evict);
				}

				this->open_handles_.emplace(normalized, handle);
				return handle;
			}

			static std::string normalize(std::string name)
			{
				std::ranges::replace(name, '/', '\\');
				return name;
			}

			std::filesystem::path game_path_;
			HANDLE storage_{};
			std::set<std::string> names_;
			mutable std::shared_mutex list_mutex_;
			mutable std::unordered_map<std::string, std::vector<std::string>> list_cache_;
			mutable std::unordered_map<std::string, HANDLE> open_handles_;
			mutable std::mutex mutex_;
		};
	}

	std::unique_ptr<source> open_casc(const std::filesystem::path& game_path)
	{
		return std::make_unique<casc_source>(game_path);
	}
}
