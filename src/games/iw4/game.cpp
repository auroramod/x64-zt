#include <std_include.hpp>

#include <game.hpp>

namespace zonetool::iw4
{
	void dump_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const converter* converter);
	void dump_asset(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const std::string& type,
		const std::string& name, const converter* converter);
	void verify_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);
	std::string list_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path);

	const game& definition()
	{
		static constexpr std::array<std::string_view, 2> binaries{"iw4mp.exe", "iw4x.exe"};
		static const game iw4
		{
			.name = "iw4",
			.display_name = "Call of Duty: Modern Warfare 2",
			.steam_folder = "Call of Duty Modern Warfare 2",
			.binaries = binaries,
			.format =
			{
				.container = xfile::container::iw4,
				.unsigned_magic = "IWffu100",
				.signed_magic = "IWff0100",
				.version = 0x114,
				.block_count = 8,
				.auth_block_size = 0x2000,
				.auth_blocks_per_group = 256,
			},
			.dump_zone = dump_zone,
			.dump_asset = dump_asset,
			.verify_zone = verify_zone,
			.list_zone = list_zone,
		};

		return iw4;
	}
}
