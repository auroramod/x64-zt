#pragma once

namespace zonetool::iw8
{
	struct loaded_asset
	{
		XAssetType type;
		void* header;
		bool referenced;
	};

	struct loaded_zone
	{
		std::string name;
		xfile::fastfile file;
		std::unique_ptr<zone_reader> reader;
		std::vector<loaded_asset> assets;
	};

	struct asset_loader
	{
		std::size_t size;
		std::size_t size_164;
		void (*read)(zone_reader& reader, void* asset);
		void (*read_164)(zone_reader& reader, void* raw_164, void* out_120);
		const char** (*name)(void* asset);
	};

	bool is_loading_164();
	void set_install_is_164(bool value);
	void* find_converted_164(const void* raw);
	void register_converted_164(const void* raw, void* converted);

	const asset_loader& get_asset_loader(XAssetType type);
	const char* get_asset_name(XAssetType type, const void* header);
	std::size_t asset_alignment(XAssetType type);

	std::unique_ptr<loaded_zone> load_zone(const std::filesystem::path& path);
}
