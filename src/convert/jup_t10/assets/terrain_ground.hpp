#pragma once

#include "terrain_data.hpp"
#include "terrain_surfaces.hpp"
#include "xsurface.hpp"

namespace zonetool::jup::converter::t10::terrain_surfaces
{
	constexpr auto max_cluster_size = 64u;
	constexpr auto lightmap_tile_size = 512u;
	constexpr auto position_scale = 1.0f / 256.0f;

	using vec3 = std::array<float, 3>;
	using layer_set = std::vector<unsigned char>;

	struct half_cell
	{
		unsigned int x;
		unsigned int y;
	};

	struct layer_sample
	{
		std::array<unsigned char, 4> layers;
		std::array<float, 4> weights;
	};

	struct ground
	{
		const StTerrainSurface* surface;
		terrain_data::grid<unsigned short> heights;
		std::optional<terrain_data::grid<unsigned char>> layers;
		std::optional<terrain_data::grid<unsigned int>> cutout;
		unsigned int tile;
		unsigned int cell_count;
		unsigned int layer_texels;
		terrain_data::distortion distortion;
		unsigned int layer_limit;
		std::vector<unsigned char> blocks;

		float left() const;
		float top() const;
		float height(std::ptrdiff_t x, std::ptrdiff_t y) const;
		unsigned char layer(std::ptrdiff_t x, std::ptrdiff_t y) const;
		layer_sample sample_layers(const half_cell& point) const;
		layer_set find_layers(std::initializer_list<half_cell> points) const;
		bool has_half_cells() const;
		bool is_solid(std::ptrdiff_t x, std::ptrdiff_t y) const;
		std::optional<float> sample_height(float x, float y) const;
		std::array<bool, 4> find_fine_edges(unsigned int x, unsigned int y) const;
		std::vector<std::array<half_cell, 3>> find_triangles(unsigned int x, unsigned int y) const;
	};

	struct mesh_vertex
	{
		vec3 position;
		unsigned int tangent_frame;
		unsigned int color;
		std::array<float, 2> lightmap_coord;
	};

	class mesh_builder
	{
	public:
		void reserve(std::size_t triangle_count, std::size_t vertex_count);
		unsigned short add_vertex(const mesh_vertex& vertex);
		void add_indices(const std::array<unsigned short, 3>& vertices);
		void finish_cluster();
		surface finish();

	protected:
		surface result_{};

	private:
		vec3 minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
		vec3 maximum_ = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
		std::vector<xsurface::triangle> triangles_;
		std::vector<unsigned short> cluster_vertices_;
		std::unordered_map<unsigned short, unsigned int> cluster_slots_;
	};

	vec3 normalize(const vec3& value);
	vec3 cross(const vec3& first, const vec3& second);
	float dot(const vec3& first, const vec3& second);
	vec3 get_normal(const ground& source, std::ptrdiff_t x, std::ptrdiff_t y);
	unsigned int pack_tangent_frame(const vec3& normal, const vec3& u_axis, const vec3& v_axis);
	std::uint64_t pack_position(const vec3& position, const vec3& origin);
	std::array<float, 2> get_lightmap_origin(const lightmap_layout& layout, unsigned int tile);
	std::array<float, 2> get_lightmap_coord(const ground& source, const lightmap_layout& layout, float x, float y);
	unsigned int count_material_layers(const Material* material);
}
