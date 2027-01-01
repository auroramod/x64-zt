#include <std_include.hpp>

#include <game.hpp>
#include <xfile/oodle.hpp>

namespace zonetool::s4
{
	void dump_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const converter* converter);
	void dump_asset(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const std::string& type,
		const std::string& name, const converter* converter);
	void verify_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);
	std::string list_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);
	void build_zone(const std::filesystem::path& zone_folder, const std::string& name);

	namespace
	{
		class layered_source final : public game_files::source
		{
		public:
			layered_source(std::unique_ptr<game_files::source> primary, std::unique_ptr<game_files::source> fallback)
				: primary_(std::move(primary))
				, fallback_(std::move(fallback))
			{
			}

			std::string description() const override
			{
				return std::format("{} + {}", this->primary_->description(), this->fallback_->description());
			}

			std::vector<std::string> list(const std::string_view extension) const override
			{
				auto names = this->primary_->list(extension);
				for (auto& name : this->fallback_->list(extension))
				{
					if (!this->primary_->exists(name))
					{
						names.emplace_back(std::move(name));
					}
				}

				return names;
			}

			bool exists(const std::string& name) const override
			{
				return this->primary_->exists(name) || this->fallback_->exists(name);
			}

			std::filesystem::path path(const std::string& name) const override
			{
				return this->primary_->exists(name) ? this->primary_->path(name) : this->fallback_->path(name);
			}

			bool read(const std::string& name, std::string& data) const override
			{
				return this->primary_->exists(name) ? this->primary_->read(name, data) : this->fallback_->read(name, data);
			}

			bool read(const std::string& name, const std::uint64_t offset, const std::size_t size, void* buffer) const override
			{
				return this->primary_->exists(name) ? this->primary_->read(name, offset, size, buffer) : this->fallback_->read(name, offset, size, buffer);
			}

		private:
			std::unique_ptr<game_files::source> primary_;
			std::unique_ptr<game_files::source> fallback_;
		};

		std::unique_ptr<game_files::source> open_files(const std::filesystem::path& game_path)
		{
			xfile::oodle::load(game_path);
			const auto has_data = std::filesystem::is_directory(game_path / "Data");
			const auto has_zone = std::filesystem::is_directory(game_path / "zone");
			if (has_zone && std::filesystem::is_directory(game_path / "zone_114"))
			{
				return std::make_unique<layered_source>(game_files::open_folder(game_path / "zone"), game_files::open_folder(game_path / "zone_114"));
			}

			if (has_data && has_zone)
			{
				return std::make_unique<layered_source>(game_files::open_folder(game_path / "zone"), game_files::open_casc(game_path));
			}

			if (!has_data && has_zone)
			{
				return game_files::open_folder(game_path / "zone");
			}

			return game_files::open_casc(game_path);
		}
	}

	const game& definition()
	{
		static constexpr std::array<std::string_view, 1> binaries{"Vanguard.exe"};
		static const game s4
		{
			.name = "s4",
			.display_name = "Call of Duty: Vanguard",
			.binaries = binaries,
			.open_files = open_files,
			.format =
			{
				.container = xfile::container::s4,
				.unsigned_magic = "IWffc100",
				.signed_magic = "IWffa100",
				.version = 11,
				.block_count = 10,
			},
			.dump_zone = dump_zone,
			.dump_asset = dump_asset,
			.verify_zone = verify_zone,
			.list_zone = list_zone,
			.build_zone = build_zone,
		};

		return s4;
	}
}
