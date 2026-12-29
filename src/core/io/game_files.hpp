#pragma once

namespace zonetool::game_files
{
	class source
	{
	public:
		source();
		virtual ~source() = default;

		std::uint64_t id() const noexcept
		{
			return this->id_;
		}

		virtual std::string description() const = 0;
		virtual std::vector<std::string> list(std::string_view extension) const = 0;
		virtual bool exists(const std::string& name) const = 0;
		virtual std::filesystem::path path(const std::string& name) const = 0;
		virtual bool read(const std::string& name, std::string& data) const = 0;
		virtual bool read(const std::string& name, std::uint64_t offset, std::size_t size, void* buffer) const = 0;

	private:
		std::uint64_t id_;
	};

	using opener = std::unique_ptr<source>(*)(const std::filesystem::path& game_path);

	std::unique_ptr<source> open_folder(const std::filesystem::path& folder);
	std::unique_ptr<source> open_casc(const std::filesystem::path& game_path);
	std::unique_ptr<source> open_memory_overlay(std::unique_ptr<source> base, std::unordered_map<std::string, std::string> files);

	void set(std::unique_ptr<source> source);
	void set_usermaps_folder(const std::filesystem::path& folder);
	std::unique_ptr<source> exchange(std::unique_ptr<source> source);
	const source& get();
	std::uint64_t source_generation() noexcept;

	void begin_memory_capture(std::size_t max_bytes);
	bool is_memory_capture_active() noexcept;
	bool capture_memory_file(const std::filesystem::path& path, const void* data, std::size_t size);
	std::unordered_map<std::string, std::string> end_memory_capture();

	void set_passthrough_xpak_folder(const std::filesystem::path& folder);
	const std::filesystem::path& get_passthrough_xpak_folder();

	std::vector<std::filesystem::path> list_zones();
	std::optional<std::filesystem::path> find_zone(std::string_view name);
	bool read(const std::filesystem::path& path, std::string& data);
	bool read(const std::filesystem::path& path, std::uint64_t offset, std::size_t size, void* buffer);
}
