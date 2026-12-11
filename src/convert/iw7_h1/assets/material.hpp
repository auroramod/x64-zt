#pragma once

namespace zonetool::iw7::converter::h1::material
{
	struct conversion_stats
	{
		std::size_t converted;
		std::size_t source_textures;
		std::size_t fallback_textures;
		std::size_t source_constants;
		std::size_t stock_constants;
		std::unordered_map<std::string, std::size_t> fallback_names;
	};

	void dump(Material* asset);
	void dump_used(const std::string& name);
	void dump_load_zone(const std::string& map_name, const GfxImage* load_image);
	void finish();
	std::optional<std::string> dump_sky_image(const GfxImage* image);
	std::optional<std::uint8_t> find_camera_region(const std::string& name);
	std::uint8_t find_world_vert_format(const std::string& name);
	bool is_occluder(const std::string& name);
}
