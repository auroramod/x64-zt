#include <std_include.hpp>

#include <game.hpp>

namespace zonetool::t7
{
	void dump_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const converter* converter);
	void dump_asset(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const std::string& type,
		const std::string& name, const converter* converter);
	void verify_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);
	std::string list_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);
	void build_zone(const std::filesystem::path& zone_folder, const std::string& name);
	std::string inspect_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);

	const game& definition()
	{
		static constexpr std::array<std::string_view, 1> binaries{"BlackOps3.exe"};
		static const game t7
		{
			.name = "t7",
			.display_name = "Call of Duty: Black Ops III",
			.steam_folder = "Call of Duty Black Ops III",
			.binaries = binaries,
			.format =
			{
				.container = xfile::container::t7,
				.unsigned_magic = "TAff0000",
				.version = 0x251,
				.block_count = 10,
			},
			.dump_zone = dump_zone,
			.dump_asset = dump_asset,
			.verify_zone = verify_zone,
			.list_zone = list_zone,
			.build_zone = build_zone,
			.inspect_zone = inspect_zone,
		};

		return t7;
	}
}
