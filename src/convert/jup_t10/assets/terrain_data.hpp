#pragma once

namespace zonetool::jup::converter::t10::terrain_data
{
	constexpr auto tile_resolution = 256u;

	template <typename T>
	struct grid
	{
		std::size_t width;
		std::vector<T> values;

		std::size_t height() const
		{
			return this->values.size() / this->width;
		}

		T at(const std::ptrdiff_t x, const std::ptrdiff_t y) const
		{
			const auto column = std::clamp<std::ptrdiff_t>(x, 0, static_cast<std::ptrdiff_t>(this->width) - 1);
			const auto row = std::clamp<std::ptrdiff_t>(y, 0, static_cast<std::ptrdiff_t>(this->height()) - 1);
			return this->values[row * this->width + column];
		}
	};

	struct distortion
	{
		float scale;
		float amplitude;
		grid<std::array<float, 2>> offsets;

		std::array<float, 2> sample(float x, float y) const;
	};

	constexpr unsigned int level_offset(const unsigned int level)
	{
		return ((1u << (level * 2)) - 1) / 3;
	}

	std::optional<std::string> read_image(const GfxImage* image);
	std::uint64_t write_stream(const std::string& data);
	void set_resident_data(zonetool::t10::DataBlob& blob, const std::string& data, utils::memory::allocator& allocator);
	void set_streamed_data(zonetool::t10::DataBlob& blob, const std::string& data);
	zonetool::t10::DataBlob* make_texture_blob(const std::string& data, unsigned int resolution, zonetool::t10::GfxPixelFormat format, bool resident,
		utils::memory::allocator& allocator);

	std::optional<grid<unsigned char>> read_layer_map(const StTerrain* asset, unsigned short index);
	std::optional<grid<unsigned int>> read_cutout_map(const StTerrain* asset, unsigned short index);
	distortion read_distortion(const StTerrain* asset);
	bool is_solid(const grid<unsigned int>& cutout, std::ptrdiff_t x, std::ptrdiff_t y);
	grid<unsigned short> read_height_map(const StTerrain* asset, const StTerrainSurface& surface);
	grid<unsigned short> resize_height_map(const grid<unsigned short>& source, unsigned int cell_count);
	void dump_height_tiles(const StTerrain* asset, const StTerrainSurface& surface, const grid<unsigned short>& heights, unsigned int level_count);
	void dump_layer_tiles(const StTerrain* asset, const StTerrainSurface& surface, unsigned int level_count);
	void convert_image_group(const StTerrainImageGroup& source, zonetool::t10::StTerrainImageGroup& result, utils::memory::allocator& allocator);
	void make_empty_nodes(const StTerrainSurface& source, zonetool::t10::StTerrainSurface& result, utils::memory::allocator& allocator);
	void convert_nodes(const StTerrainSurface& source, zonetool::t10::StTerrainSurface& result, utils::memory::allocator& allocator);
}
