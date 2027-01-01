#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_surfaces.hpp"

#include "gfximage.hpp"
#include "material.hpp"
#include "st_terrain.hpp"
#include "terrain_data.hpp"
#include "terrain_light.hpp"

#include <DirectXPackedVector.h>

#include <formats/images/image_compress.hpp>
#include <formats/maps/umbra_tome.hpp>

namespace zonetool::jup::converter::t10::terrain_surfaces
{
	namespace target = zonetool::t10;

	namespace
	{
		constexpr auto chunk_cells = 64u;
		constexpr auto cluster_columns = 8u;
		constexpr auto cluster_rows = 4u;
		constexpr auto max_ground_layers = 3u;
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
			unsigned int cell_count;
			unsigned int layer_texels;
			terrain_data::distortion distortion;
			unsigned int layer_limit;

			float left() const
			{
				return this->surface->center[0] - this->surface->halfWidth;
			}

			float top() const
			{
				return this->surface->center[1] - this->surface->halfWidth;
			}

			float height(const std::ptrdiff_t x, const std::ptrdiff_t y) const
			{
				return this->surface->center[2] + this->surface->heightOffset + this->heights.at(x, y) / 65535.0f * this->surface->heightScale;
			}

			unsigned char layer(const std::ptrdiff_t x, const std::ptrdiff_t y) const
			{
				const auto value = this->layers ? this->layers->at(x, y) : static_cast<unsigned char>(0);
				return value < this->surface->layerMaterialsCount ? value : static_cast<unsigned char>(0);
			}

			layer_sample sample_layers(const half_cell& point) const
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

			layer_set find_layers(const std::initializer_list<half_cell> points) const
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

			bool has_half_cells() const
			{
				constexpr auto max_split_cells = 512u;
				return this->cell_count <= max_split_cells;
			}

			bool is_solid(const std::ptrdiff_t x, const std::ptrdiff_t y) const
			{
				return !this->cutout || terrain_data::is_solid(*this->cutout, x, y);
			}

			std::optional<float> sample_height(const float x, const float y) const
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
		};

		template <typename T>
		T* insert(const T* source, const std::size_t count, const std::size_t position, const std::vector<T>& added, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count + added.size());
			if (source)
			{
				std::memcpy(result, source, position * sizeof(T));
				std::memcpy(result + position + added.size(), source + position, (count - position) * sizeof(T));
			}
			std::memcpy(result + position, added.data(), added.size() * sizeof(T));
			return result;
		}

		vec3 normalize(const vec3& value)
		{
			const auto length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
			return {value[0] / length, value[1] / length, value[2] / length};
		}

		std::vector<ground> read_grounds(const StTerrain* asset)
		{
			std::vector<ground> result;
			for (auto i = 0u; i < asset->surfaceCount; i++)
			{
				const auto& surface = asset->surfaces[i];
				auto heights = terrain_data::read_height_map(asset, surface);
				const auto cell_count = static_cast<unsigned int>(heights.width - 1);
				auto layers = terrain_data::read_layer_map(asset, surface.layerImageIndex);
				if (layers && std::bit_floor(layers->width) != cell_count)
				{
					throw std::runtime_error(std::format("terrain surface {} has a {} texel layer map for {} cells", i, layers->width, cell_count));
				}

				result.push_back({&surface, std::move(heights), std::move(layers), terrain_data::read_cutout_map(asset, surface.cutoutImageIndex), cell_count});
			}

			for (auto& fine : result)
			{
				auto snapped = fine.heights;
				for (auto y = 0u; y <= fine.cell_count; y++)
				{
					for (auto x = 0u; x <= fine.cell_count; x++)
					{
						if (x && y && x != fine.cell_count && y != fine.cell_count)
						{
							continue;
						}

						for (const auto& coarse : result)
						{
							if (coarse.surface->texelSize <= fine.surface->texelSize)
							{
								continue;
							}

							if (const auto height = coarse.sample_height(fine.left() + x * fine.surface->texelSize, fine.top() + y * fine.surface->texelSize))
							{
								const auto value = (*height - fine.surface->center[2] - fine.surface->heightOffset) / fine.surface->heightScale * 65535.0f;
								snapped.values[y * snapped.width + x] = static_cast<unsigned short>(std::clamp(std::lround(value), 0l, 65535l));
							}
						}
					}
				}
				fine.heights = std::move(snapped);
			}
			return result;
		}

		std::vector<std::size_t> count_layers(const ground& source)
		{
			std::vector<std::size_t> result(std::max(source.surface->layerMaterialsCount, 1u));
			for (auto y = 0u; y <= source.cell_count; y++)
			{
				for (auto x = 0u; x <= source.cell_count; x++)
				{
					result[source.layer(x, y)]++;
				}
			}
			return result;
		}

		layer_set get_cell_layers(const ground& source, const std::vector<std::size_t>& usage, const unsigned int x, const unsigned int y)
		{
			const auto left = x * 2, top = y * 2;
			auto result = source.find_layers({{left, top}, {left + 1, top}, {left + 2, top}, {left, top + 1}, {left + 1, top + 1}, {left + 2, top + 1},
				{left, top + 2}, {left + 1, top + 2}, {left + 2, top + 2}});
			if (result.size() > source.layer_limit)
			{
				std::ranges::sort(result, std::greater{}, [&](const unsigned char layer) { return usage[layer]; });
				result.resize(source.layer_limit);
				std::ranges::sort(result);
			}
			return result;
		}

		std::vector<layer_set> find_layer_sets(const ground& source, const std::vector<std::size_t>& usage)
		{
			std::map<layer_set, std::size_t> cell_counts;
			for (auto y = 0u; y < source.cell_count; y++)
			{
				for (auto x = 0u; x < source.cell_count; x++)
				{
					if (source.is_solid(x, y))
					{
						cell_counts[get_cell_layers(source, usage, x, y)]++;
					}
				}
			}

			std::vector<layer_set> result;
			for (const auto& set : cell_counts | std::views::keys)
			{
				if (std::ranges::none_of(cell_counts | std::views::keys, [&](const layer_set& other)
				{
					return other.size() > set.size() && std::ranges::includes(other, set);
				}))
				{
					result.push_back(set);
				}
			}

			std::ranges::stable_sort(result, std::greater{}, [&](const layer_set& set)
			{
				return std::accumulate(cell_counts.begin(), cell_counts.end(), std::size_t{}, [&](const std::size_t total, const auto& entry)
				{
					return total + (std::ranges::includes(set, entry.first) ? entry.second : 0);
				});
			});
			return result;
		}

		vec3 get_normal(const ground& source, const std::ptrdiff_t x, const std::ptrdiff_t y)
		{
			const auto count = static_cast<std::ptrdiff_t>(source.cell_count);
			const auto left = std::max<std::ptrdiff_t>(x - 1, 0), right = std::min(x + 1, count);
			const auto top = std::max<std::ptrdiff_t>(y - 1, 0), bottom = std::min(y + 1, count);
			return normalize({(source.height(left, y) - source.height(right, y)) / ((right - left) * source.surface->texelSize),
				(source.height(x, top) - source.height(x, bottom)) / ((bottom - top) * source.surface->texelSize), 1.0f});
		}

		unsigned int pack_tangent_frame(const vec3& normal)
		{
			const auto tangent = normalize({1.0f - normal[0] * normal[0], -normal[0] * normal[1], -normal[0] * normal[2]});
			const vec3 bitangent = {normal[1] * tangent[2] - normal[2] * tangent[1], normal[2] * tangent[0] - normal[0] * tangent[2],
				normal[0] * tangent[1] - normal[1] * tangent[0]};
			const DirectX::XMMATRIX rotation(tangent[0], tangent[1], tangent[2], 0.0f, bitangent[0], bitangent[1], bitangent[2], 0.0f,
				normal[0], normal[1], normal[2], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);

			std::array<float, 4> quaternion{};
			DirectX::XMStoreFloat4(reinterpret_cast<DirectX::XMFLOAT4*>(quaternion.data()), DirectX::XMQuaternionRotationMatrix(rotation));
			const auto largest = static_cast<unsigned int>(std::ranges::max_element(quaternion, {}, [](const float value) { return std::abs(value); })
				- quaternion.begin());
			const auto sign = quaternion[largest] < 0.0f ? -1.0f : 1.0f;

			auto result = largest << 30 | 1u << 29; // the v axis is -y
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

		class surface_builder
		{
		public:
			surface_builder(const ground& source, const world_terrain& terrain, const unsigned int blend, const unsigned int tile,
				const unsigned int left, const unsigned int top)
				: source_(source), blend_(terrain.blends[blend]), layout_(terrain.lightmap), tile_(tile)
			{
				const auto right = std::min(left + chunk_cells, source.cell_count);
				const auto bottom = std::min(top + chunk_cells, source.cell_count);
				auto minimum = std::numeric_limits<float>::max();
				for (auto y = top; y <= bottom; y++)
				{
					for (auto x = left; x <= right; x++)
					{
						minimum = std::min(minimum, source.height(x, y));
					}
				}

				this->result_.blend = blend;
				this->result_.layer_count = static_cast<unsigned int>(this->blend_.layers.size()) + 1;
				this->result_.origin = {source.left() + left * source.surface->texelSize, source.top() + top * source.surface->texelSize, std::floor(minimum)};
			}

			void add_cell(const unsigned int x, const unsigned int y)
			{
				const std::array<half_cell, 4> corners = {{{x * 2, y * 2}, {x * 2, y * 2 + 2}, {x * 2 + 2, y * 2 + 2}, {x * 2 + 2, y * 2}}};
				const half_cell center = {x * 2 + 1, y * 2 + 1};

				std::vector<half_cell> outline;
				for (auto i = 0u; i < corners.size(); i++)
				{
					const auto& next = corners[(i + 1) % corners.size()];
					const half_cell middle = {(corners[i].x + next.x) / 2, (corners[i].y + next.y) / 2};
					outline.push_back(corners[i]);
					if (this->source_.has_half_cells() && this->source_.find_layers({corners[i], middle, next}).size() > 1)
					{
						outline.push_back(middle);
					}
				}

				if (this->triangles_.size() + outline.size() > max_cluster_size || this->cluster_vertices_.size() + outline.size() + 1 > max_cluster_size)
				{
					this->finish_cluster();
				}

				if (!this->source_.has_half_cells() || (outline.size() == corners.size() && this->source_.find_layers({corners[0], center}).size() == 1))
				{
					this->add_triangle({corners[0], corners[1], corners[2]});
					this->add_triangle({corners[0], corners[2], corners[3]});
					return;
				}

				for (auto i = 0u; i < outline.size(); i++)
				{
					this->add_triangle({center, outline[i], outline[(i + 1) % outline.size()]});
				}
			}

			void add_block(const unsigned int x, const unsigned int y, const unsigned int size, const std::array<bool, 4>& has_fine_edges)
			{
				const std::array<half_cell, 4> corners = {{{x * 2, y * 2}, {x * 2, (y + size) * 2}, {(x + size) * 2, (y + size) * 2}, {(x + size) * 2, y * 2}}};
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

				if (this->triangles_.size() + outline.size() > max_cluster_size || this->cluster_vertices_.size() + outline.size() + 1 > max_cluster_size)
				{
					this->finish_cluster();
				}

				for (auto i = 0u; i < outline.size(); i++)
				{
					this->add_triangle({half_cell{x * 2 + size, y * 2 + size}, outline[i], outline[(i + 1) % outline.size()]});
				}
			}

			void finish_cluster()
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

			surface finish()
			{
				for (auto axis = 0u; axis < 3; axis++)
				{
					this->result_.bounds.midPoint[axis] = (this->minimum_[axis] + this->maximum_[axis]) * 0.5f;
					this->result_.bounds.halfSize[axis] = (this->maximum_[axis] - this->minimum_[axis]) * 0.5f;
				}
				return std::move(this->result_);
			}

		private:
			const ground& source_;
			const layer_blend& blend_;
			const lightmap_layout& layout_;
			unsigned int tile_;
			surface result_{};
			vec3 minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
			vec3 maximum_ = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
			std::unordered_map<unsigned int, unsigned short> vertices_;
			std::vector<xsurface::triangle> triangles_;
			std::vector<unsigned short> cluster_vertices_;
			std::unordered_map<unsigned short, unsigned int> cluster_slots_;

			unsigned int get_layer_weights(const half_cell& point) const
			{
				const auto sample = this->source_.sample_layers(point);
				std::array<float, max_ground_layers> weights{};
				auto lowest = max_ground_layers;
				for (auto i = 0u; i < sample.layers.size(); i++)
				{
					const auto position = std::ranges::upper_bound(this->blend_.layers, sample.layers[i]) - this->blend_.layers.begin();
					const auto slot = static_cast<unsigned int>(std::max<std::ptrdiff_t>(position - 1, 0));
					weights[slot] += sample.weights[i];
					lowest = std::min(lowest, slot);
				}

				auto result = 0xFFu | 0xFFu << (8 * this->blend_.layers.size()); // the last layer is the color map
				for (auto i = 1u; i < this->blend_.layers.size(); i++)
				{
					const auto weight = i == lowest ? 1.0f : std::min(weights[i] * 2.0f, 1.0f);
					result |= static_cast<unsigned int>(std::lround(weight * 255.0f)) << (8 * i);
				}
				return result;
			}

			void add_triangle(const std::array<half_cell, 3>& corners)
			{
				auto& indices = this->triangles_.emplace_back();
				for (auto i = 0u; i < indices.size(); i++)
				{
					const auto vertex = this->add_vertex(corners[i]);
					const auto [entry, is_new] = this->cluster_slots_.try_emplace(vertex, static_cast<unsigned int>(this->cluster_vertices_.size()));
					if (is_new)
					{
						this->cluster_vertices_.push_back(vertex);
					}
					indices[i] = entry->second;
				}
			}

			unsigned short add_vertex(const half_cell& point)
			{
				const auto [entry, is_new] = this->vertices_.try_emplace(point.y * (this->source_.cell_count * 2 + 1) + point.x, static_cast<unsigned short>(this->vertices_.size()));
				if (!is_new)
				{
					return entry->second;
				}

				const auto& surface = *this->source_.surface;
				const auto x = point.x * 0.5f;
				const auto y = point.y * 0.5f;
				const auto left = point.x / 2, right = (point.x + 1) / 2, top = point.y / 2, bottom = (point.y + 1) / 2;
				const vec3 position = {this->source_.left() + x * surface.texelSize, this->source_.top() + y * surface.texelSize,
					(this->source_.height(left, top) + this->source_.height(right, bottom)) * 0.5f};
				const auto first_normal = get_normal(this->source_, left, top), second_normal = get_normal(this->source_, right, bottom);
				for (auto axis = 0u; axis < 3; axis++)
				{
					this->minimum_[axis] = std::min(this->minimum_[axis], position[axis]);
					this->maximum_[axis] = std::max(this->maximum_[axis], position[axis]);
				}

				this->result_.positions.push_back(pack_position(position, this->result_.origin));
				this->result_.tangent_frames.push_back(pack_tangent_frame(normalize({first_normal[0] + second_normal[0], first_normal[1] + second_normal[1],
					first_normal[2] + second_normal[2]})));
				this->result_.colors.push_back(this->get_layer_weights(point));

				const auto fraction_x = x / this->source_.cell_count;
				const auto fraction_y = y / this->source_.cell_count;
				const auto [tile_x, tile_y] = get_lightmap_origin(this->layout_, this->tile_);
				this->result_.lightmap_coords.push_back({(tile_x + 0.5f + fraction_x * (lightmap_tile_size - 1)) / (this->layout_.width * (this->layout_.grows_in_width ? 2 : 1)),
					(tile_y + 0.5f + fraction_y * (lightmap_tile_size - 1)) / (this->layout_.height * (this->layout_.grows_in_width ? 1 : 2))});

				for (const auto layer : this->blend_.layers)
				{
					const auto& transform = surface.layerMaterials[layer].stFromXYZ;
					this->result_.texture_coords.push_back({position[0] * transform[0] + position[1] * transform[1] + position[2] * transform[2] + transform[3],
						position[0] * transform[4] + position[1] * transform[5] + position[2] * transform[6] + transform[7]});
				}
				this->result_.texture_coords.push_back({(x + 0.5f) / this->source_.layer_texels, (y + 0.5f) / this->source_.layer_texels});
				return entry->second;
			}
		};

		bool is_flat(const ground& source, const unsigned int left, const unsigned int top, const unsigned int size)
		{
			const auto tolerance = source.surface->texelSize / 32.0f;
			for (auto y = 0u; y <= size; y++)
			{
				for (auto x = 0u; x <= size; x++)
				{
					const auto column = static_cast<float>(x) / size, row = static_cast<float>(y) / size;
					const auto height = std::lerp(std::lerp(source.height(left, top), source.height(left + size, top), column),
						std::lerp(source.height(left, top + size), source.height(left + size, top + size), column), row);
					if (std::abs(height - source.height(left + x, top + y)) > tolerance)
					{
						return false;
					}
				}
			}
			return true;
		}

		std::vector<unsigned char> find_flat_blocks(const ground& source, const std::vector<unsigned int>& cell_sets, const std::vector<bool>& is_blended)
		{
			std::vector<unsigned char> result(cell_sets.size(), 1);
			for (const auto size : {8u, 4u, 2u})
			{
				for (auto block = 0u; block < cell_sets.size() / (size * size); block++)
				{
					const auto left = block % (source.cell_count / size) * size;
					const auto top = block / (source.cell_count / size) * size;
					const auto first = top * source.cell_count + left;
					auto is_uniform = result[first] == 1 && source.is_solid(left, top);
					for (auto i = 0u; is_uniform && i < size * size; i++)
					{
						const auto cell = first + i / size * source.cell_count + i % size;
						is_uniform = cell_sets[cell] == cell_sets[first] && !is_blended[cell];
					}

					if (is_uniform && is_flat(source, left, top, size))
					{
						for (auto row = 0u; row < size; row++)
						{
							std::fill_n(result.begin() + first + row * source.cell_count, size, static_cast<unsigned char>(size));
						}
					}
				}
			}
			return result;
		}

		std::array<bool, 4> find_fine_edges(const ground& source, const std::vector<unsigned char>& blocks, const unsigned int x, const unsigned int y)
		{
			const auto size = static_cast<std::ptrdiff_t>(blocks[y * source.cell_count + x]);
			const auto count = static_cast<std::ptrdiff_t>(source.cell_count);
			const auto has_other_size = [&](const std::ptrdiff_t first_column, const std::ptrdiff_t first_row, const std::ptrdiff_t step_x, const std::ptrdiff_t step_y)
			{
				for (std::ptrdiff_t i = 0; i < size; i++)
				{
					const auto column = first_column + i * step_x, row = first_row + i * step_y;
					if (column >= 0 && row >= 0 && column < count && row < count && blocks[row * count + column] != size)
					{
						return true;
					}
				}
				return false;
			};

			const auto left = static_cast<std::ptrdiff_t>(x), top = static_cast<std::ptrdiff_t>(y);
			return {has_other_size(left - 1, top, 0, 1), has_other_size(left, top + size, 1, 0), has_other_size(left + size, top, 0, 1), has_other_size(left, top - 1, 1, 0)};
		}

		void build_surfaces(const ground& source, const unsigned int tile, world_terrain& result)
		{
			const auto usage = count_layers(source);
			const auto sets = find_layer_sets(source, usage);
			const auto first_blend = static_cast<unsigned int>(result.blends.size());
			for (const auto& set : sets)
			{
				auto text = std::format("terrain_{:016x}_{}", bare_hash(result.asset->name.value), tile);
				for (const auto layer : set)
				{
					text += std::format("_{}", layer);
				}
				const auto dominant = *std::ranges::max_element(set, {}, [&](const unsigned char layer) { return usage[layer]; });
				result.blends.push_back({source.surface, set, dominant, bare_hash(target::xhash(text).value)});
			}

			std::vector<unsigned int> cell_sets(source.cell_count * source.cell_count, static_cast<unsigned int>(sets.size()));
			std::vector<bool> is_blended(cell_sets.size());
			for (auto y = 0u; y < source.cell_count; y++)
			{
				for (auto x = 0u; x < source.cell_count; x++)
				{
					if (source.is_solid(x, y))
					{
						const auto layers = get_cell_layers(source, usage, x, y);
						const auto set = std::ranges::find_if(sets, [&](const layer_set& entry) { return std::ranges::includes(entry, layers); });
						cell_sets[y * source.cell_count + x] = static_cast<unsigned int>(set - sets.begin());
						is_blended[y * source.cell_count + x] = layers.size() > 1;
					}
				}
			}

			const auto blocks = find_flat_blocks(source, cell_sets, is_blended);
			for (auto set = 0u; set < sets.size(); set++)
			{
				for (auto chunk = 0u; chunk < source.cell_count * source.cell_count / (chunk_cells * chunk_cells); chunk++)
				{
					const auto left = chunk % (source.cell_count / chunk_cells) * chunk_cells;
					const auto top = chunk / (source.cell_count / chunk_cells) * chunk_cells;
					surface_builder builder(source, result, first_blend + set, tile, left, top);
					for (auto block = 0u; block < chunk_cells * chunk_cells / (cluster_columns * cluster_rows); block++)
					{
						const auto block_x = left + block % (chunk_cells / cluster_columns) * cluster_columns;
						const auto block_y = top + block / (chunk_cells / cluster_columns) * cluster_rows;
						for (auto cell = 0u; cell < cluster_columns * cluster_rows; cell++)
						{
							const auto x = block_x + cell % cluster_columns;
							const auto y = block_y + cell / cluster_columns;
							if (cell_sets[y * source.cell_count + x] != set)
							{
								continue;
							}

							const unsigned int size = blocks[y * source.cell_count + x];
							if (size == 1)
							{
								builder.add_cell(x, y);
							}
							else if (x % size == 0 && y % size == 0)
							{
								builder.add_block(x, y, size, find_fine_edges(source, blocks, x, y));
							}
						}
						builder.finish_cluster();
					}

					if (auto surface = builder.finish(); surface.triangle_count)
					{
						result.surfaces.push_back(std::move(surface));
					}
				}
			}
		}

		const GfxLightmapAtlasDataTemp* find_lightmaps(const GfxWorld* world, const unsigned int zone)
		{
			const auto* asset = static_cast<const GfxWorldTransientZone*>(db_find_asset(ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE,
				xhash_name(world->transientZones[zone]->name)));
			return asset ? asset->tempLightmapData : nullptr;
		}

		std::optional<lightmap_layout> make_lightmap_layout(const GfxWorld* world, const unsigned int zone, const unsigned int tile_count)
		{
			const auto* lightmaps = find_lightmaps(world, zone);
			if (!lightmaps || lightmaps->numLightmaps != 1)
			{
				return {};
			}

			const auto& textures = lightmaps->lightmaps[0].textures;
			const auto has_compressed_light = textures[1].desc.format == GFX_PF_BC6H;
			const std::array<unsigned int, 3> formats = {GFX_PF_BC4, has_compressed_light ? GFX_PF_BC6H : GFX_PF_R11G11B10F, GFX_PF_BC5};
			for (auto i = 0u; i < formats.size(); i++)
			{
				if (static_cast<unsigned int>(textures[i].desc.format) != formats[i] || !textures[i].pixels)
				{
					return {};
				}
			}

			const lightmap_layout result = {textures[0].desc.width, textures[0].desc.height, textures[0].desc.width <= textures[0].desc.height,
				has_compressed_light, lightmaps->firstLightmapIndex};
			return (result.width / lightmap_tile_size) * (result.height / lightmap_tile_size) >= tile_count ? std::optional(result) : std::nullopt;
		}

		template <typename T>
		T* shift_references(const T* source, const std::size_t count, const world_terrain& terrain, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count);
			std::ranges::transform(source, source + count, result, [&](const T value)
			{
				return static_cast<T>(value >= terrain.first_surface ? value + terrain.surfaces.size() : value);
			});
			return result;
		}

		target::GfxWorldUgbSurfData make_ugb_record(const surface& surface, const zone_offsets& offsets, unsigned int& vertex_offset)
		{
			const auto advance = [&](const std::size_t size)
			{
				const auto result = vertex_offset;
				vertex_offset += static_cast<unsigned int>(size);
				return result;
			};

			target::GfxWorldUgbSurfData result{};
			std::ranges::copy(surface.origin, result.xyzOrigin);
			result.xyzScale = position_scale;
			result.transientZone = offsets.zone;
			result.unknown14 = 0xFFFF;
			result.layerCount = surface.layer_count;
			result.vertexCount = static_cast<unsigned int>(surface.positions.size());
			result.packedIndexSize = static_cast<unsigned int>(surface.packed_indices.size());
			result.xyzOffset = advance(surface.positions.size() * sizeof(surface.positions[0]));
			result.tangentFrameOffset = advance(surface.tangent_frames.size() * sizeof(surface.tangent_frames[0]));
			result.lmapCoordOffset = advance(surface.lightmap_coords.size() * sizeof(surface.lightmap_coords[0]));
			result.colorOffset = advance(surface.colors.size() * sizeof(surface.colors[0]));
			result.texCoordOffset = advance(surface.texture_coords.size() * sizeof(surface.texture_coords[0]));
			const auto normal_transforms = advance(surface.positions.size() * sizeof(unsigned int));
			std::fill_n(result.normalTransformOffset, surface.layer_count - 1, normal_transforms);
			return result;
		}

		unsigned int align_vertex_data(const unsigned int size)
		{
			return (size + 3) & ~3u;
		}

		constexpr auto identity_normal_transform = 0xFF8080FFu;

		template <typename T>
		void append_values(std::string& data, const std::vector<T>& values)
		{
			data.append(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(T));
		}

		std::string make_vertex_data(const world_terrain& terrain)
		{
			std::string result;
			for (const auto& surface : terrain.surfaces)
			{
				append_values(result, surface.positions);
				append_values(result, surface.tangent_frames);
				append_values(result, surface.lightmap_coords);
				append_values(result, surface.colors);
				append_values(result, surface.texture_coords);
				append_values(result, std::vector(surface.positions.size(), identity_normal_transform));
			}
			return result;
		}

		std::vector<unsigned int> make_lightmap_colors(const ground& source, const target::GfxLightGridChunkList& grid)
		{
			constexpr auto sample_height = 24.0f;
			std::vector<std::optional<vec3>> lights(lightmap_tile_size * lightmap_tile_size);
			for (auto i = 0u; i < lights.size(); i++)
			{
				const auto column = static_cast<float>(i % lightmap_tile_size) / (lightmap_tile_size - 1) * source.cell_count;
				const auto row = static_cast<float>(i / lightmap_tile_size) / (lightmap_tile_size - 1) * source.cell_count;
				const auto x = source.left() + column * source.surface->texelSize;
				const auto y = source.top() + row * source.surface->texelSize;
				const auto normal = get_normal(source, std::lround(column), std::lround(row));
				lights[i] = terrain_light::sample_irradiance(grid, {x, y, source.sample_height(x, y).value_or(0.0f) + sample_height}, normal);
			}

			vec3 open_light = {1.0f, 1.0f, 1.0f};
			for (auto channel = 0u; channel < 3; channel++)
			{
				std::vector<float> values;
				for (const auto& light : lights)
				{
					if (light)
					{
						values.push_back((*light)[channel]);
					}
				}
				if (!values.empty())
				{
					std::ranges::nth_element(values, values.begin() + values.size() / 2);
					open_light[channel] = values[values.size() / 2];
				}
			}

			std::vector<unsigned int> result;
			result.reserve(lights.size());
			for (const auto& light : lights)
			{
				const auto value = light.value_or(open_light);
				DirectX::PackedVector::XMFLOAT3PK packed;
				DirectX::PackedVector::XMStoreFloat3PK(&packed, DirectX::XMVectorSet(value[0], value[1], value[2], 0.0f));
				result.push_back(packed.v);
			}
			return result;
		}

		DirectX::ScratchImage make_light_image(const std::vector<unsigned int>& colors, const bool is_compressed)
		{
			DirectX::ScratchImage result;
			if (FAILED(result.Initialize2D(DXGI_FORMAT_R11G11B10_FLOAT, lightmap_tile_size, lightmap_tile_size, 1, 1))
				|| result.GetPixelsSize() != colors.size() * sizeof(colors[0]))
			{
				throw std::runtime_error("cannot make the terrain lightmap");
			}
			std::memcpy(result.GetPixels(), colors.data(), result.GetPixelsSize());
			if (!is_compressed)
			{
				return result;
			}

			auto compressed = image_compress::compress(result, DXGI_FORMAT_BC6H_UF16, DirectX::TEX_COMPRESS_DEFAULT);
			if (!compressed)
			{
				throw std::runtime_error("cannot compress the terrain lightmap");
			}
			return std::move(*compressed);
		}

		struct texel_block
		{
			unsigned int side;
			std::string bytes;
		};

		void grow_texture(target::GfxImageRaw& texture, const lightmap_layout& layout, const texel_block& fill, utils::memory::allocator& allocator)
		{
			const auto row_size = layout.width / fill.side * fill.bytes.size();
			const auto row_count = layout.height / fill.side;
			const auto source_size = row_size * row_count;
			if (texture.desc.totalSize != source_size)
			{
				throw std::runtime_error(std::format("a lightmap texture has {} bytes, expected {}", static_cast<unsigned int>(texture.desc.totalSize), source_size));
			}

			std::string filled_row;
			for (auto i = 0u; i < layout.width / fill.side; i++)
			{
				filled_row += fill.bytes;
			}

			auto* pixels = allocator.allocate_array<char>(source_size * 2);
			for (auto row = 0u; row < row_count; row++)
			{
				std::memcpy(pixels + row * row_size * (layout.grows_in_width ? 2 : 1), texture.pixels + row * row_size, row_size);
				std::memcpy(pixels + (layout.grows_in_width ? (row * 2 + 1) * row_size : source_size + row * row_size), filled_row.data(), row_size);
			}

			texture.pixels = pixels;
			texture.desc.totalSize = static_cast<unsigned int>(source_size * 2);
			(layout.grows_in_width ? texture.desc.width : texture.desc.height) *= 2;
		}

		void grow_lightmaps(const world_terrain& terrain, const target::GfxLightGridChunkList& light_grid, target::GfxWorldTransientZone& zone,
			utils::memory::allocator& allocator)
		{
			auto& textures = zone.tempLightmapData->lightmaps[0].textures;
			const std::string half_ambient = {'\x87', '\x87', 0, 0, 0, 0, 0, 0};
			const std::string center = {'\x80', '\x80', 0, 0, 0, 0, 0, 0};
			grow_texture(textures[0], terrain.lightmap, {4, half_ambient}, allocator);
			grow_texture(textures[1], terrain.lightmap, terrain.lightmap.has_compressed_light ? texel_block{4, std::string(16, '\0')} : texel_block{1, std::string(4, '\0')}, allocator);
			grow_texture(textures[2], terrain.lightmap, {4, center + center}, allocator);

			const auto grounds = read_grounds(terrain.asset);
			for (auto tile = 0u; tile < grounds.size(); tile++)
			{
				const auto values = make_lightmap_colors(grounds[tile], light_grid);
				const auto image = make_light_image(values, terrain.lightmap.has_compressed_light);
				const auto& source = *image.GetImage(0, 0, 0);
				const auto side = terrain.lightmap.has_compressed_light ? 4u : 1u;
				const auto texel_size = source.rowPitch * side / lightmap_tile_size;
				const auto [left, top] = get_lightmap_origin(terrain.lightmap, tile);
				for (auto row = 0u; row < lightmap_tile_size / side; row++)
				{
					const auto offset = (static_cast<std::size_t>(top) / side + row) * (textures[1].desc.width / side) + static_cast<std::size_t>(left) / side;
					std::memcpy(textures[1].pixels + offset * texel_size, source.pixels + row * source.rowPitch, source.rowPitch);
				}
			}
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

		const Material* find_layered_material(const GfxWorld* world, const unsigned int layer_count, const unsigned int opaque_count)
		{
			std::map<std::uint64_t, std::vector<const Material*>> techsets;
			for (auto i = 0u; i < opaque_count; i++)
			{
				const auto* material = world->surfaces.materials[i];
				if (material && material->techniqueSet && material->constantTable && material->cameraRegion == CAMERA_REGION_LIT_OPAQUE
					&& (material->unknown10 & MATERIAL_UNKNOWN10_WORLD) && count_material_layers(material) == layer_count)
				{
					techsets[material->techniqueSet->name.value].push_back(material);
				}
			}

			const auto best = std::ranges::max_element(techsets, {}, [](const auto& entry) { return entry.second.size(); });
			return best != techsets.end() ? best->second.front() : nullptr;
		}

		struct layer_slot
		{
			unsigned char base;
			unsigned char layer;
		};

		std::optional<layer_slot> find_layer_slot(const unsigned char slot, const unsigned char main_slots_end)
		{
			if (slot < main_slots_end)
			{
				return layer_slot{static_cast<unsigned char>(slot & ~3), static_cast<unsigned char>(slot & 3)};
			}

			for (const auto base : {MATERIAL_TEXTURE_LAYER_TINT_MASK, MATERIAL_TEXTURE_LAYER_UNKNOWN38})
			{
				if (slot >= base && slot < base + 4)
				{
					return layer_slot{static_cast<unsigned char>(base), static_cast<unsigned char>(slot - base)};
				}
			}
			return {};
		}

		template <typename T>
		const T* find_slot(const unsigned short* entries, const unsigned int count, const T* table, const unsigned char slot)
		{
			const auto entry = std::find_if(entries, entries + count, [&](const unsigned short value) { return (value & 0xFF) == slot; });
			return entry != entries + count ? table + (*entry >> 8) : nullptr;
		}

		void set_layers(const layer_blend& blend, GfxImage* color_map, Material& result, utils::memory::allocator& allocator)
		{
			const auto get_layer_material = [&](const unsigned int layer)
			{
				return blend.terrain->layerMaterials[blend.layers[layer < blend.layers.size() ? layer : 0]].material;
			};

			auto* texture_slots = allocator.allocate_array<unsigned short>(result.unknown18Count);
			auto* textures = allocator.allocate_array<GfxImage*>(result.unknown18Count);
			for (auto i = 0u; i < result.unknown18Count; i++)
			{
				const auto slot = static_cast<unsigned char>(result.unknown28[i] & 0xFF);
				texture_slots[i] = static_cast<unsigned short>(i << 8 | slot);
				textures[i] = result.textureTable[result.unknown28[i] >> 8];
				const auto layer_slot = find_layer_slot(slot, 0x14);
				if (!layer_slot)
				{
					continue;
				}

				const auto* source = get_layer_material(layer_slot->layer);
				if (layer_slot->layer == blend.layers.size() && layer_slot->base == 0)
				{
					textures[i] = color_map;
				}
				else if (const auto* image = find_slot(source->unknown28, source->unknown18Count, source->textureTable, layer_slot->base))
				{
					textures[i] = *image;
				}
			}

			auto* constant_slots = allocator.allocate_array<unsigned short>(result.unknown38Count);
			auto* constants = allocator.allocate_array<vec4_t>(result.unknown38Count);
			const auto* dominant = blend.terrain->layerMaterials[blend.dominant].material;
			for (auto i = 0u; i < result.unknown38Count; i++)
			{
				const auto slot = static_cast<unsigned char>(result.unknown38[i] & 0xFF);
				constant_slots[i] = static_cast<unsigned short>(i << 8 | slot);
				std::memcpy(constants[i], result.constantTable[result.unknown38[i] >> 8], sizeof(vec4_t));

				const auto layer_slot = slot < 0x1C ? find_layer_slot(slot, 0x1C) : std::nullopt;
				const auto* source = layer_slot ? get_layer_material(layer_slot->layer) : nullptr;
				const auto* constant = source ? find_slot(source->unknown38, source->unknown38Count, source->constantTable, layer_slot->base) : nullptr;
				if (!constant)
				{
					continue;
				}

				std::memcpy(constants[i], *constant, sizeof(vec4_t));
				if (layer_slot->layer != blend.layers.size())
				{
					continue;
				}

				if (layer_slot->base == 0)
				{
					auto* layer = reinterpret_cast<MaterialLayerFlagsConstant*>(constants[i]);
					layer->flags &= ~(MATERIAL_LAYER_BLEND_MODES | MATERIAL_LAYER_HAS_NORMAL | MATERIAL_LAYER_HAS_EMISSIVE | MATERIAL_LAYER_HAS_MASK
						| MATERIAL_LAYER_HAS_HEIGHT | MATERIAL_LAYER_HAS_TINT_MASK);
					layer->flags |= MATERIAL_LAYER_COLOR_BLEND_OVERLAY | MATERIAL_LAYER_NORMAL_BLEND_NONE | MATERIAL_LAYER_HAS_COLOR;
				}
				else if (layer_slot->base == 0xC)
				{
					std::ranges::fill(reinterpret_cast<MaterialLayerColorConstant*>(constants[i])->averageColor, static_cast<unsigned char>(0x80));
				}
			}

			result.contents = dominant->contents;
			result.surfaceFlags = dominant->surfaceFlags;
			result.unknown28 = texture_slots;
			result.textureTable = textures;
			result.textureCount = result.unknown18Count;
			result.unknown38 = constant_slots;
			result.constantTable = constants;
			result.constantCount = result.unknown38Count;
		}

		unsigned int find_layer_limit(const world_terrain& terrain)
		{
			auto result = 0u;
			for (auto layer_count = 2u; layer_count <= max_ground_layers + 1; layer_count++)
			{
				if (!find_layered_material(terrain.world, layer_count, terrain.first_material))
				{
					break;
				}
				result = layer_count - 1;
			}

			if (!result)
			{
				throw std::runtime_error("the world has no layered material");
			}
			return result;
		}

		Bounds find_tome_bounds(const world_terrain& terrain, const std::string& tome, const umbra_tome::UmbraTomeHeader& header)
		{
			std::array<float, 6> box{};
			std::memcpy(box.data(), header.boundsMin, sizeof(box));
			if (terrain.world->umbra.tomeCount > 1)
			{
				std::vector<std::array<float, 6>> objects(header.objectCount);
				std::memcpy(objects.data(), tome.data() + header.objectBounds, objects.size() * sizeof(objects[0]));
				const auto tile = std::ranges::max_element(objects, {}, [](const std::array<float, 6>& object)
				{
					return (object[3] - object[0]) * (object[4] - object[1]) * (object[5] - object[2]);
				});
				box = tile != objects.end() ? *tile : box;
			}

			Bounds result{};
			for (auto axis = 0u; axis < 3; axis++)
			{
				result.midPoint[axis] = (box[axis] + box[3 + axis]) * 0.5f;
				result.halfSize[axis] = (box[3 + axis] - box[axis]) * 0.5f;
			}
			return result;
		}

		GfxImage* dump_color_map(const StTerrain* asset, const StTerrainSurface& surface, utils::memory::allocator& allocator)
		{
			const auto* source = surface.colorImageIndex < asset->flattenedImagesCount ? asset->flattenedImages[surface.colorImageIndex] : nullptr;
			if (!source || source->format != GFX_PF_BC1)
			{
				throw std::runtime_error("the terrain color map is not on disk");
			}

			auto* result = allocator.allocate<GfxImage>();
			std::memcpy(result, source, sizeof(*result));
			result->name.value = xhash(std::format("hash_{:016x}_terrain_color", bare_hash(source->name.value))).value;
			result->format = GFX_PF_BC1_SRGB;
			gfximage::dump(result);
			return result;
		}

		std::optional<world_terrain> build(const GfxWorld* world)
		{
			const auto* asset = static_cast<const StTerrain*>(db_find_asset(ASSET_TYPE_ST_TERRAIN, xhash_name(world->name)));
			if (!asset || !asset->surfaceCount || st_terrain::is_supported(asset))
			{
				return {};
			}

			const auto name = xhash_name(world->name);
			const auto fail = [&](const std::string_view reason) -> std::optional<world_terrain>
			{
				ZONETOOL_WARNING("gfxworld \"%s\": the terrain has no world surfaces, %s", name.data(), reason.data());
				return {};
			};

			const auto* surfaces = reinterpret_cast<const GfxWorldSurface*>(world->surfaces.surfaces);
			if (!surfaces || !world->transientZones[0])
			{
				return fail("the world has no surfaces");
			}

			if (world->smodels.lmapTransformsCount)
			{
				return fail("the static models use the lightmap");
			}

			const auto layout = make_lightmap_layout(world, 0, asset->surfaceCount);
			if (!layout)
			{
				return fail("the lightmap has no room or an unknown format");
			}

			try
			{
				world_terrain result{.world = world, .asset = asset, .lightmap = *layout};
				std::memcpy(&result.first_material, world->surfaces.unknown14 + 4, sizeof(result.first_material));
				result.first_surface = static_cast<unsigned int>(std::find_if(surfaces, surfaces + world->surfaces.count, [&](const GfxWorldSurface& surface)
				{
					return surface.materialIndex >= result.first_material;
				}) - surfaces);

				const auto distortion = terrain_data::read_distortion(asset);
				const auto layer_limit = find_layer_limit(result);
				auto grounds = read_grounds(asset);
				for (auto tile = 0u; tile < grounds.size(); tile++)
				{
					auto& ground = grounds[tile];
					const auto color_map = ground.surface->colorImageIndex < asset->flattenedImagesCount ? asset->flattenedImages[ground.surface->colorImageIndex] : nullptr;
					ground.distortion = distortion;
					ground.layer_limit = layer_limit;
					ground.layer_texels = color_map ? color_map->width : ground.cell_count;
					build_surfaces(ground, tile, result);
				}
				return result;
			}
			catch (const std::exception& error)
			{
				return fail(error.what());
			}
		}
	}

	const world_terrain* find()
	{
		static std::unordered_map<const GfxWorld*, std::optional<world_terrain>> terrains;

		const GfxWorld* world{};
		db_enum_assets(ASSET_TYPE_GFXWORLD, [&](void* header)
		{
			world = static_cast<const GfxWorld*>(header);
		});
		if (!world)
		{
			return nullptr;
		}

		auto entry = terrains.find(world);
		if (entry == terrains.end())
		{
			entry = terrains.emplace(world, build(world)).first;
		}
		return entry->second ? &*entry->second : nullptr;
	}

	void append_to_world(const world_terrain& terrain, const zone_offsets& offsets, target::GfxWorldData& data, utils::memory::allocator& allocator)
	{
		auto& surfaces = data.surfaces;
		const auto added = static_cast<unsigned int>(terrain.surfaces.size());
		const auto added_materials = static_cast<unsigned int>(terrain.blends.size());

		std::vector<target::GfxWorldSurface> records;
		std::vector<target::GfxWorldUgbSurfData> ugb_records;
		std::vector<std::array<float, 4>> quantization;
		std::vector<Bounds> bounds;
		std::vector<unsigned int> indices(added);
		std::iota(indices.begin(), indices.end(), terrain.first_surface);

		auto vertex_offset = align_vertex_data(offsets.vertices);
		auto next = offsets;
		for (const auto& surface : terrain.surfaces)
		{
			auto ugb = make_ugb_record(surface, offsets, vertex_offset);
			ugb.packedIndexOffset = next.packed_indices;

			auto& record = records.emplace_back();
			record.xyzOffset = ugb.xyzOffset;
			record.vertListOffset = next.indices;
			record.firstCluster = next.clusters;
			record.ugbIndex = surfaces.ugbSurfDataCount + static_cast<unsigned int>(ugb_records.size());
			record.materialIndex = terrain.first_material + surface.blend;
			record.triCount = static_cast<unsigned short>(surface.triangle_count);
			record.clusterCount = static_cast<unsigned short>(surface.clusters.size());
			record.vertexCount = static_cast<unsigned short>(surface.positions.size());
			record.transientZone = static_cast<unsigned short>(offsets.zone);
			record.unknown1C = target::GFX_SURFACE_MASK_OPAQUE;
			record.flags = target::GFX_WORLD_SURFACE_UNKNOWN_1;
			record.unknown20 = 0xFFFF;
			record.packedIndexOffset = next.packed_indices;

			ugb_records.push_back(ugb);
			quantization.push_back({surface.origin[0], surface.origin[1], surface.origin[2], position_scale});
			bounds.push_back(surface.bounds);
			next.indices += static_cast<unsigned int>(surface.vertex_list.size());
			next.clusters += static_cast<unsigned int>(surface.clusters.size());
			next.packed_indices += static_cast<unsigned int>(surface.packed_indices.size());
		}

		auto* source_records = reinterpret_cast<target::GfxWorldSurface*>(surfaces.surfaces);
		for (auto i = terrain.first_surface; i < surfaces.count; i++)
		{
			source_records[i].materialIndex += source_records[i].materialIndex >= terrain.first_material ? added_materials : 0;
		}

		surfaces.surfaces = reinterpret_cast<unsigned char*>(insert(source_records, surfaces.count, terrain.first_surface, records, allocator));
		surfaces.surfaceBounds = reinterpret_cast<unsigned char*>(insert(reinterpret_cast<Bounds*>(surfaces.surfaceBounds), surfaces.count, terrain.first_surface,
			bounds, allocator));
		surfaces.surfaceTransientZones = insert(surfaces.surfaceTransientZones, surfaces.count, terrain.first_surface,
			std::vector(added, static_cast<unsigned short>(offsets.zone)), allocator);
		surfaces.surfaceIndices = insert(shift_references(surfaces.surfaceIndices, surfaces.count, terrain, allocator), surfaces.count, terrain.first_surface,
			indices, allocator);
		surfaces.ugbSurfData = reinterpret_cast<unsigned char*>(insert(reinterpret_cast<target::GfxWorldUgbSurfData*>(surfaces.ugbSurfData), surfaces.ugbSurfDataCount,
			surfaces.ugbSurfDataCount, ugb_records, allocator));
		surfaces.vertexQuantization = reinterpret_cast<unsigned char*>(insert(reinterpret_cast<std::array<float, 4>*>(surfaces.vertexQuantization),
			surfaces.ugbSurfDataCount, surfaces.ugbSurfDataCount, quantization, allocator));

		std::vector<target::Material*> materials;
		for (const auto& blend : terrain.blends)
		{
			materials.push_back(name_reference<target::Material>(blend.material, allocator));
		}
		surfaces.materials = insert(surfaces.materials, surfaces.materialCount, terrain.first_material, materials, allocator);
		if (surfaces.materialFlags)
		{
			surfaces.materialFlags = insert(surfaces.materialFlags, surfaces.materialCount, terrain.first_material, std::vector(added_materials, 0xFFFFFFFFu), allocator);
		}

		auto* groups = reinterpret_cast<target::GfxWorldSurfaceGroup*>(surfaces.surfaceGroups);
		for (auto i = 0u; i < surfaces.surfaceGroupCount; i++)
		{
			for (auto* index : {&groups[i].startSurfIndex, &groups[i].endSurfIndex})
			{
				*index += *index > terrain.first_surface || (*index == terrain.first_surface && i) ? added : 0;
			}
		}

		auto& planes = data.dpvsPlanes;
		if (planes.surfaceIndices)
		{
			planes.surfaceIndices = insert(shift_references(planes.surfaceIndices, planes.surfaceIndexCount, terrain, allocator), planes.surfaceIndexCount,
				planes.surfaceIndexCount, indices, allocator);
			planes.surfaceIndexCount += added;
		}

		unsigned int world_surface_count{};
		std::memcpy(&world_surface_count, surfaces.unknown4, sizeof(world_surface_count));
		world_surface_count += added;
		std::memcpy(surfaces.unknown4, &world_surface_count, sizeof(world_surface_count));
		if (std::ranges::any_of(surfaces.unknownF0.unknown0, [](const char value) { return value != 0; }))
		{
			std::memcpy(surfaces.unknownF0.unknown0, &world_surface_count, sizeof(world_surface_count));
		}

		auto* ranges = reinterpret_cast<unsigned int*>(surfaces.unknown18); // material range ends, then surface range ends
		for (auto i = 0u; i < sizeof(surfaces.unknown18) / sizeof(unsigned int); i++)
		{
			if (i == 1 || i == 2)
			{
				ranges[i] += added_materials;
			}
			else if (ranges[i] >= terrain.first_surface)
			{
				ranges[i] += added;
			}
		}

		surfaces.count += added;
		surfaces.ugbSurfDataCount += added;
		surfaces.materialCount += added_materials;
		surfaces.unknownB0Size = (surfaces.materialCount + 3) & ~3u;
		surfaces.unknownB0 = allocator.allocate_array<unsigned char>(surfaces.unknownB0Size);
		ZONETOOL_INFO("gfxworld \"%s\": %u terrain surfaces with %u materials", xhash_name(terrain.world->name).data(), added, added_materials);
	}

	void append_to_stream_tree(const world_terrain& terrain, target::GfxWorldShaders& tree, utils::memory::allocator& allocator)
	{
		target::GfxStreamTreeVolumes header{};
		if (tree.loadDef.program && tree.loadDef.flags & target::SHADER_LOAD_DEF_RESIDENT && tree.loadDef.programSize >= sizeof(header))
		{
			std::memcpy(&header, tree.loadDef.program, sizeof(header));
		}

		const auto* source_infos = reinterpret_cast<const target::GfxStreamTreeAssetInfo*>(tree.unknown38);
		const auto info_count = static_cast<std::size_t>(tree.unknown40Count) + tree.unknown42Count;
		const auto count_volumes = [&](const std::size_t count)
		{
			return std::accumulate(source_infos, source_infos + count, std::size_t{}, [](const std::size_t total, const target::GfxStreamTreeAssetInfo& info)
			{
				return total + info.volumeCount;
			});
		};

		if (!header.volumeCount || header.volumeCount != count_volumes(info_count)
			|| sizeof(header) + header.volumeCount * sizeof(target::GfxStreamTreeVolume) > tree.loadDef.programSize)
		{
			ZONETOOL_WARNING("gfxworld \"%s\": the terrain materials stay at low resolution, the stream tree has no resident volumes",
				xhash_name(terrain.world->name).data());
			return;
		}

		std::vector<target::Material*> materials;
		std::vector<target::GfxStreamTreeAssetInfo> infos;
		std::vector<target::GfxStreamTreeVolume> volumes;
		for (auto i = 0u; i < terrain.blends.size(); i++)
		{
			const auto& blend = terrain.blends[i];
			const auto get_radius = [&](const unsigned char layer) { return blend.terrain->layerMaterials[layer].himipInvSqRadius; };
			const auto radius = get_radius(*std::ranges::min_element(blend.layers, {}, get_radius));

			auto& info = infos.emplace_back();
			info.himipInvSqRadius = radius;
			info.assetIndex = static_cast<unsigned short>(tree.materialCount + i);
			for (const auto& surface : terrain.surfaces)
			{
				if (surface.blend != i)
				{
					continue;
				}

				auto& volume = volumes.emplace_back();
				std::ranges::copy(surface.bounds.midPoint, volume.center);
				std::ranges::transform(surface.bounds.halfSize, volume.halfSize, [](const float value) { return static_cast<unsigned short>(std::ceil(value)); });
				volume.himipInvSqRadius = radius;
				info.volumeCount++;
			}
			materials.push_back(name_reference<target::Material>(blend.material, allocator));
		}

		const auto* source_volumes = reinterpret_cast<const target::GfxStreamTreeVolume*>(tree.loadDef.program + sizeof(header));
		const auto* all_volumes = insert(source_volumes, header.volumeCount, count_volumes(tree.unknown40Count), volumes, allocator);
		header.volumeCount += static_cast<unsigned int>(volumes.size());

		const auto volumes_size = header.volumeCount * sizeof(target::GfxStreamTreeVolume);
		tree.loadDef.programSize = static_cast<unsigned int>((sizeof(header) + volumes_size + 15) & ~std::size_t{15});
		tree.loadDef.program = allocator.allocate_array<char>(tree.loadDef.programSize);
		std::memcpy(tree.loadDef.program, &header, sizeof(header));
		std::memcpy(tree.loadDef.program + sizeof(header), all_volumes, volumes_size);

		tree.unknown38 = reinterpret_cast<unsigned char*>(insert(source_infos, info_count, tree.unknown40Count, infos, allocator));
		tree.unknown40Count += static_cast<unsigned short>(infos.size());
		tree.materials = insert(tree.materials, tree.materialCount, tree.materialCount, materials, allocator);
		tree.materialCount += static_cast<unsigned int>(materials.size());
	}

	void scale_lightmap_coords(const world_terrain& terrain, const unsigned int zone, char* vertex_data, const unsigned int size)
	{
		const auto* records = reinterpret_cast<const GfxWorldUgbSurfData*>(terrain.world->surfaces.ugbSurfData);
		std::set<unsigned int> scaled;
		for (auto i = 0u; i < terrain.world->surfaces.ugbSurfDataCount; i++)
		{
			const auto& record = records[i];
			if (record.transientZone != zone || !record.lmapCoordOffset || record.unknown18 != terrain.lightmap.index || !scaled.emplace(record.lmapCoordOffset).second
				|| record.lmapCoordOffset + record.vertexCount * sizeof(vec2_t) > size)
			{
				continue;
			}

			auto* coords = reinterpret_cast<vec2_t*>(vertex_data + record.lmapCoordOffset);
			for (auto vertex = 0u; vertex < record.vertexCount; vertex++)
			{
				coords[vertex][terrain.lightmap.grows_in_width ? 0 : 1] *= 0.5f;
			}
		}
	}

	bool overlaps(const surface& surface, const Bounds& bounds)
	{
		for (auto axis = 0u; axis < 3; axis++)
		{
			if (std::abs(surface.bounds.midPoint[axis] - bounds.midPoint[axis]) >= surface.bounds.halfSize[axis] + bounds.halfSize[axis])
			{
				return false;
			}
		}
		return true;
	}

	void append_to_zone(const world_terrain& terrain, const target::GfxLightGridChunkList& light_grid, target::GfxWorldTransientZone& zone,
		utils::memory::allocator& allocator)
	{
		std::vector<unsigned short> vertex_list;
		std::vector<target::XSurfaceTriCluster> clusters;
		std::string packed_indices;
		for (const auto& surface : terrain.surfaces)
		{
			vertex_list.append_range(surface.vertex_list);
			clusters.append_range(surface.clusters);
			packed_indices += surface.packed_indices;
		}

		auto& verts = zone.drawVerts;
		const auto vertex_data = make_vertex_data(terrain);
		const auto vertex_offset = align_vertex_data(verts.posDataSize);
		verts.posData = insert(verts.posData, vertex_offset, vertex_offset, std::vector(vertex_data.begin(), vertex_data.end()), allocator);
		verts.posDataSize = vertex_offset + static_cast<unsigned int>(vertex_data.size());

		const auto index_count = verts.indexCount;
		vertex_list.resize(((index_count + vertex_list.size() + 1) & ~std::size_t{1}) - index_count);
		verts.indices = insert(verts.indices, index_count, index_count, vertex_list, allocator);
		verts.indexCount = index_count + static_cast<unsigned int>(vertex_list.size());

		verts.unknown28 = reinterpret_cast<char*>(insert(reinterpret_cast<target::XSurfaceTriCluster*>(verts.unknown28), verts.unknown28Count, verts.unknown28Count,
			clusters, allocator));
		verts.unknown28Count += static_cast<unsigned int>(clusters.size());
		verts.unknown30 = insert(verts.unknown30, verts.unknown30Size, verts.unknown30Size, std::vector(packed_indices.begin(), packed_indices.end()), allocator);
		verts.unknown30Size += static_cast<unsigned int>(packed_indices.size());

		grow_lightmaps(terrain, light_grid, zone, allocator);
	}

	std::string append_to_tome(const world_terrain& terrain, const std::string& tome)
	{
		umbra_tome::UmbraTomeHeader header{};
		const auto fits = [&](const std::uint64_t offset, const std::uint64_t size) { return offset && offset + size <= tome.size(); };
		if (tome.size() >= sizeof(header))
		{
			std::memcpy(&header, tome.data(), sizeof(header));
		}

		if (header.size != tome.size() || !header.objectCount || !fits(header.objectBounds, header.objectCount * 24ull)
			|| (header.userIDStarts && !fits(header.userIDStarts, (header.objectCount + 1ull) * 4)))
		{
			throw std::runtime_error("the umbra tome header does not match its data");
		}

		std::vector<unsigned int> starts(header.objectCount + 1);
		std::iota(starts.begin(), starts.end(), 0u);
		if (header.userIDStarts)
		{
			std::memcpy(starts.data(), tome.data() + header.userIDStarts, starts.size() * sizeof(unsigned int));
		}
		if (!fits(header.userIDs, starts.back() * 4ull))
		{
			throw std::runtime_error("the umbra tome user ids do not fit the tome");
		}

		std::vector<unsigned int> ids(starts.back());
		std::memcpy(ids.data(), tome.data() + header.userIDs, ids.size() * sizeof(unsigned int));

		const auto added = static_cast<unsigned int>(terrain.surfaces.size());
		std::vector<unsigned int> new_starts, new_ids;
		std::vector<bool> is_hosted(added), is_visible(added);
		const auto tome_bounds = find_tome_bounds(terrain, tome, header);
		std::ranges::transform(terrain.surfaces, is_visible.begin(), [&](const surface& entry) { return overlaps(entry, tome_bounds); });

		for (auto i = 0u; i < header.objectCount; i++)
		{
			new_starts.push_back(static_cast<unsigned int>(new_ids.size()));
			for (auto j = starts[i]; j < starts[i + 1]; j++)
			{
				const auto is_surface = (ids[j] & 0xF0000000) == target::UMBRA_USER_ID_SURFACE;
				new_ids.push_back(is_surface && ids[j] >= terrain.first_surface ? ids[j] + added : ids[j]);
			}

			std::array<float, 6> object{};
			std::memcpy(object.data(), tome.data() + header.objectBounds + i * sizeof(object), sizeof(object));
			for (auto j = 0u; j < added; j++)
			{
				const auto& bounds = terrain.surfaces[j].bounds;
				auto is_inside = static_cast<bool>(is_visible[j]);
				for (auto axis = 0u; axis < 3; axis++)
				{
					is_inside &= object[axis] <= std::max(bounds.midPoint[axis] - bounds.halfSize[axis], tome_bounds.midPoint[axis] - tome_bounds.halfSize[axis])
						&& object[3 + axis] >= std::min(bounds.midPoint[axis] + bounds.halfSize[axis], tome_bounds.midPoint[axis] + tome_bounds.halfSize[axis]);
				}

				if (is_inside)
				{
					new_ids.push_back(target::UMBRA_USER_ID_SURFACE | (terrain.first_surface + j));
					is_hosted[j] = true;
				}
			}
		}
		new_starts.push_back(static_cast<unsigned int>(new_ids.size()));

		if (new_ids == ids)
		{
			return tome;
		}

		if (const auto missing = std::ranges::count(is_visible, true) - std::ranges::count(is_hosted, true))
		{
			ZONETOOL_WARNING("gfxworld \"%s\": no object of the umbra tome holds %u of %u terrain surfaces", xhash_name(terrain.world->name).data(),
				static_cast<unsigned int>(missing), static_cast<unsigned int>(std::ranges::count(is_visible, true)));
		}

		auto result = tome;
		const auto append = [&](const std::vector<unsigned int>& values)
		{
			result.resize((result.size() + 15) & ~std::size_t{15});
			const auto offset = static_cast<unsigned int>(result.size());
			append_values(result, values);
			return offset;
		};

		header.userIDStarts = append(new_starts);
		header.userIDs = append(new_ids);
		result.resize((result.size() + 15) & ~std::size_t{15});
		header.size = static_cast<unsigned int>(result.size());
		std::memcpy(result.data(), &header, sizeof(header));
		return result;
	}

	void dump_materials(const world_terrain& terrain)
	{
		utils::memory::allocator allocator;
		std::map<const StTerrainSurface*, GfxImage*> color_maps;
		for (const auto& blend : terrain.blends)
		{
			auto& color_map = color_maps[blend.terrain];
			color_map = color_map ? color_map : dump_color_map(terrain.asset, *blend.terrain, allocator);

			auto material = *find_layered_material(terrain.world, static_cast<unsigned int>(blend.layers.size()) + 1, terrain.first_material);
			material.name.value = blend.material;
			set_layers(blend, color_map, material, allocator);
			material::dump(&material);
		}
	}
}
