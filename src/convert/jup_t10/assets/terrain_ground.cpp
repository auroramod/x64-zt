#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_ground.hpp"

#include <DirectXMath.h>

namespace zonetool::jup::converter::t10::terrain_surfaces
{
	float ground::left() const
	{
		return this->surface->center[0] - this->surface->halfWidth;
	}

	float ground::top() const
	{
		return this->surface->center[1] - this->surface->halfWidth;
	}

	float ground::height(const std::ptrdiff_t x, const std::ptrdiff_t y) const
	{
		return this->surface->center[2] + this->surface->heightOffset + this->heights.at(x, y) / 65535.0f * this->surface->heightScale;
	}

	unsigned char ground::layer(const std::ptrdiff_t x, const std::ptrdiff_t y) const
	{
		const auto value = this->layers ? this->layers->at(x, y) : static_cast<unsigned char>(0);
		return value < this->surface->layerMaterialsCount ? value : static_cast<unsigned char>(0);
	}

	layer_sample ground::sample_layers(const half_cell& point) const
	{
		std::array<float, 2> texel = {point.x * 0.5f, point.y * 0.5f};
		if (this->distortion.amplitude > 0.0f)
		{
			const auto size = this->surface->halfWidth * 2.0f;
			const auto offset = this->distortion.sample(this->left() + texel[0] * this->surface->texelSize, this->top() + texel[1] * this->surface->texelSize);
			for (auto axis = 0u; axis < texel.size(); axis++)
			{
				const auto position = texel[axis] * this->surface->texelSize;
				const auto amplitude = std::min({this->distortion.amplitude, position, size - position});
				texel[axis] += offset[axis] * amplitude / this->surface->texelSize;
			}
		}

		const auto x = static_cast<std::ptrdiff_t>(std::floor(texel[0])), y = static_cast<std::ptrdiff_t>(std::floor(texel[1]));
		const auto right = texel[0] - x, bottom = texel[1] - y;
		return {{this->layer(x, y), this->layer(x + 1, y), this->layer(x, y + 1), this->layer(x + 1, y + 1)},
			{(1.0f - right) * (1.0f - bottom), right * (1.0f - bottom), (1.0f - right) * bottom, right * bottom}};
	}

	layer_set ground::find_layers(const std::initializer_list<half_cell> points) const
	{
		layer_set result;
		for (const auto& point : points)
		{
			const auto sample = this->sample_layers(point);
			for (auto i = 0u; i < sample.layers.size(); i++)
			{
				if (sample.weights[i] > 0.0f && !std::ranges::contains(result, sample.layers[i]))
				{
					result.push_back(sample.layers[i]);
				}
			}
		}
		std::ranges::sort(result);
		return result;
	}

	bool ground::has_half_cells() const
	{
		constexpr auto max_split_cells = 512u;
		return this->cell_count <= max_split_cells;
	}

	bool ground::is_solid(const std::ptrdiff_t x, const std::ptrdiff_t y) const
	{
		return !this->cutout || terrain_data::is_solid(*this->cutout, x, y);
	}

	std::optional<float> ground::sample_height(const float x, const float y) const
	{
		const auto column = (x - this->left()) / this->surface->texelSize;
		const auto row = (y - this->top()) / this->surface->texelSize;
		if (column < 0.0f || row < 0.0f || column > static_cast<float>(this->cell_count) || row > static_cast<float>(this->cell_count))
		{
			return {};
		}

		const auto cell_x = static_cast<std::ptrdiff_t>(column);
		const auto cell_y = static_cast<std::ptrdiff_t>(row);
		return std::lerp(std::lerp(this->height(cell_x, cell_y), this->height(cell_x + 1, cell_y), column - cell_x),
			std::lerp(this->height(cell_x, cell_y + 1), this->height(cell_x + 1, cell_y + 1), column - cell_x), row - cell_y);
	}

	std::array<bool, 4> ground::find_fine_edges(const unsigned int x, const unsigned int y) const
	{
		const auto size = static_cast<std::ptrdiff_t>(this->blocks[y * this->cell_count + x]);
		const auto count = static_cast<std::ptrdiff_t>(this->cell_count);
		const auto has_other_size = [&](const std::ptrdiff_t first_column, const std::ptrdiff_t first_row, const std::ptrdiff_t step_x, const std::ptrdiff_t step_y)
		{
			for (std::ptrdiff_t i = 0; i < size; i++)
			{
				const auto column = first_column + i * step_x, row = first_row + i * step_y;
				if (column >= 0 && row >= 0 && column < count && row < count && this->blocks[row * count + column] != size)
				{
					return true;
				}
			}
			return false;
		};

		const auto left = static_cast<std::ptrdiff_t>(x), top = static_cast<std::ptrdiff_t>(y);
		return {has_other_size(left - 1, top, 0, 1), has_other_size(left, top + size, 1, 0), has_other_size(left + size, top, 0, 1), has_other_size(left, top - 1, 1, 0)};
	}

	std::vector<std::array<half_cell, 3>> ground::find_triangles(const unsigned int x, const unsigned int y) const
	{
		const unsigned int size = this->blocks[y * this->cell_count + x];
		const std::array<half_cell, 4> corners = {{{x * 2, y * 2}, {x * 2, (y + size) * 2}, {(x + size) * 2, (y + size) * 2}, {(x + size) * 2, y * 2}}};
		if (size == 1)
		{
			return {{corners[0], corners[1], corners[2]}, {corners[0], corners[2], corners[3]}};
		}

		const auto has_fine_edges = this->find_fine_edges(x, y);
		std::vector<half_cell> outline;
		for (auto i = 0u; i < corners.size(); i++)
		{
			const auto& next = corners[(i + 1) % corners.size()];
			const auto count = has_fine_edges[i] ? size : 1;
			for (auto step = 0u; step < count; step++)
			{
				outline.push_back({(corners[i].x * (count - step) + next.x * step) / count, (corners[i].y * (count - step) + next.y * step) / count});
			}
		}

		std::vector<std::array<half_cell, 3>> result;
		for (auto i = 0u; i < outline.size(); i++)
		{
			result.push_back({half_cell{x * 2 + size, y * 2 + size}, outline[i], outline[(i + 1) % outline.size()]});
		}
		return result;
	}

	void mesh_builder::reserve(const std::size_t triangle_count, const std::size_t vertex_count)
	{
		if (this->triangles_.size() + triangle_count > max_cluster_size || this->cluster_vertices_.size() + vertex_count > max_cluster_size)
		{
			this->finish_cluster();
		}
	}

	unsigned short mesh_builder::add_vertex(const mesh_vertex& vertex)
	{
		for (auto axis = 0u; axis < 3; axis++)
		{
			this->minimum_[axis] = std::min(this->minimum_[axis], vertex.position[axis]);
			this->maximum_[axis] = std::max(this->maximum_[axis], vertex.position[axis]);
		}

		this->result_.positions.push_back(pack_position(vertex.position, this->result_.origin));
		this->result_.tangent_frames.push_back(vertex.tangent_frame);
		this->result_.colors.push_back(vertex.color);
		this->result_.lightmap_coords.push_back(vertex.lightmap_coord);
		return static_cast<unsigned short>(this->result_.positions.size() - 1);
	}

	void mesh_builder::add_indices(const std::array<unsigned short, 3>& vertices)
	{
		auto& indices = this->triangles_.emplace_back();
		for (auto i = 0u; i < indices.size(); i++)
		{
			const auto [entry, is_new] = this->cluster_slots_.try_emplace(vertices[i], static_cast<unsigned int>(this->cluster_vertices_.size()));
			if (is_new)
			{
				this->cluster_vertices_.push_back(vertices[i]);
			}
			indices[i] = entry->second;
		}
	}

	void mesh_builder::finish_cluster()
	{
		if (this->triangles_.empty())
		{
			return;
		}

		auto& cluster = this->result_.clusters.emplace_back();
		std::array<std::uint64_t, 3> minimum, maximum{};
		minimum.fill(0x1FFFFF);
		for (const auto vertex : this->cluster_vertices_)
		{
			for (auto axis = 0u; axis < 3; axis++)
			{
				const auto value = this->result_.positions[vertex] >> (21 * axis) & 0x1FFFFF;
				minimum[axis] = std::min(minimum[axis], value);
				maximum[axis] = std::max(maximum[axis], value);
			}
		}

		cluster.mins = minimum[0] | minimum[1] << 21 | minimum[2] << 42;
		cluster.maxs = maximum[0] | maximum[1] << 21 | maximum[2] << 42;
		cluster.triOffset = this->result_.triangle_count;
		cluster.lastTri = static_cast<unsigned int>(this->triangles_.size()) - 1;
		cluster.vertListOffset = static_cast<unsigned int>(this->result_.vertex_list.size());
		cluster.lastVert = static_cast<unsigned int>(this->cluster_vertices_.size()) - 1;
		cluster.packedIndexOffset = static_cast<unsigned int>(this->result_.packed_indices.size());
		this->result_.packed_indices += xsurface::pack_cluster(this->triangles_, static_cast<unsigned int>(this->cluster_vertices_.size()), cluster.indexDeltaBits);
		this->result_.triangle_count += static_cast<unsigned int>(this->triangles_.size());
		this->result_.vertex_list.append_range(this->cluster_vertices_);

		this->triangles_.clear();
		this->cluster_vertices_.clear();
		this->cluster_slots_.clear();
	}

	surface mesh_builder::finish()
	{
		for (auto axis = 0u; axis < 3; axis++)
		{
			this->result_.bounds.midPoint[axis] = (this->minimum_[axis] + this->maximum_[axis]) * 0.5f;
			this->result_.bounds.halfSize[axis] = (this->maximum_[axis] - this->minimum_[axis]) * 0.5f;
		}
		return std::move(this->result_);
	}

	vec3 normalize(const vec3& value)
	{
		const auto length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
		return {value[0] / length, value[1] / length, value[2] / length};
	}

	vec3 cross(const vec3& first, const vec3& second)
	{
		return {first[1] * second[2] - first[2] * second[1], first[2] * second[0] - first[0] * second[2], first[0] * second[1] - first[1] * second[0]};
	}

	float dot(const vec3& first, const vec3& second)
	{
		return first[0] * second[0] + first[1] * second[1] + first[2] * second[2];
	}

	vec3 get_normal(const ground& source, const std::ptrdiff_t x, const std::ptrdiff_t y)
	{
		const auto count = static_cast<std::ptrdiff_t>(source.cell_count);
		const auto left = std::max<std::ptrdiff_t>(x - 1, 0), right = std::min(x + 1, count);
		const auto top = std::max<std::ptrdiff_t>(y - 1, 0), bottom = std::min(y + 1, count);
		return normalize({(source.height(left, y) - source.height(right, y)) / ((right - left) * source.surface->texelSize),
			(source.height(x, top) - source.height(x, bottom)) / ((bottom - top) * source.surface->texelSize), 1.0f});
	}

	unsigned int pack_tangent_frame(const vec3& normal, const vec3& u_axis, const vec3& v_axis)
	{
		const auto height = dot(normal, u_axis);
		const auto tangent = normalize({u_axis[0] - normal[0] * height, u_axis[1] - normal[1] * height, u_axis[2] - normal[2] * height});
		const auto bitangent = cross(normal, tangent);
		const DirectX::XMMATRIX rotation(tangent[0], tangent[1], tangent[2], 0.0f, bitangent[0], bitangent[1], bitangent[2], 0.0f,
			normal[0], normal[1], normal[2], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);

		std::array<float, 4> quaternion{};
		DirectX::XMStoreFloat4(reinterpret_cast<DirectX::XMFLOAT4*>(quaternion.data()), DirectX::XMQuaternionRotationMatrix(rotation));
		const auto largest = static_cast<unsigned int>(std::ranges::max_element(quaternion, {}, [](const float value) { return std::abs(value); })
			- quaternion.begin());
		const auto sign = quaternion[largest] < 0.0f ? -1.0f : 1.0f;

		auto result = largest << 30 | static_cast<unsigned int>(dot(bitangent, v_axis) < 0.0f) << 29;
		auto shift = 0u;
		for (auto i = 0u; i < quaternion.size(); i++)
		{
			if (i == largest)
			{
				continue;
			}

			const auto limit = shift == 20 ? 511.0f : 1023.0f;
			const auto value = std::clamp((quaternion[i] * sign / std::numbers::sqrt2_v<float> + 0.5f) * limit, 0.0f, limit);
			result |= static_cast<unsigned int>(std::lround(value)) << shift;
			shift += 10;
		}
		return result;
	}

	std::uint64_t pack_position(const vec3& position, const vec3& origin)
	{
		std::uint64_t result{};
		for (auto axis = 0u; axis < 3; axis++)
		{
			result |= static_cast<std::uint64_t>(std::llround((position[axis] - origin[axis]) / position_scale)) << (21 * axis);
		}
		return result;
	}

	std::array<float, 2> get_lightmap_origin(const lightmap_layout& layout, const unsigned int tile)
	{
		const auto columns = layout.width / lightmap_tile_size;
		return {static_cast<float>(tile % columns * lightmap_tile_size + (layout.grows_in_width ? layout.width : 0)),
			static_cast<float>(tile / columns * lightmap_tile_size + (layout.grows_in_width ? 0 : layout.height))};
	}

	std::array<float, 2> get_lightmap_coord(const ground& source, const lightmap_layout& layout, const float x, const float y)
	{
		const auto [tile_x, tile_y] = get_lightmap_origin(layout, source.tile);
		return {(tile_x + 0.5f + x / source.cell_count * (lightmap_tile_size - 1)) / (layout.width * (layout.grows_in_width ? 2 : 1)),
			(tile_y + 0.5f + y / source.cell_count * (lightmap_tile_size - 1)) / (layout.height * (layout.grows_in_width ? 1 : 2))};
	}

	unsigned int count_material_layers(const Material* material)
	{
		for (auto i = 0u; i < material->unknown38Count; i++)
		{
			if ((material->unknown38[i] & 0xFF) == 0x24)
			{
				unsigned int flags{};
				std::memcpy(&flags, material->constantTable[material->unknown38[i] >> 8], sizeof(flags));
				return flags & 0x80 ? 0 : 1 + std::popcount(flags & 0x3800u);
			}
		}
		return 0;
	}
}
