#include <std_include.hpp>

#include "../include.hpp"
#include "lightgrid.hpp"

#include <DirectXPackedVector.h>

namespace zonetool::jup::converter::t10::lightgrid
{
	namespace
	{
		namespace target = zonetool::t10;

		constexpr auto cell_units = 64;
		constexpr auto coefficient_count = 27;

		using point = std::array<double, 3>;
		using coefficients = std::array<double, coefficient_count>;

		struct tetrahedron_sample
		{
			std::array<double, 4> weights;
			unsigned int index;
		};

		class volume_sampler
		{
		public:
			explicit volume_sampler(const GfxLightGridVolume& volume)
				: probes_(reinterpret_cast<const target::GfxLightGridProbe*>(volume.unknown60))
				, positions_(reinterpret_cast<const vec3_t*>(volume.unknown70->unknown10))
				, tetrahedra_(reinterpret_cast<const std::array<unsigned int, 4>*>(volume.unknown70->unknown18))
				, neighbors_(reinterpret_cast<const std::array<unsigned int, 4>*>(volume.unknown70->unknown20))
				, visibility_(reinterpret_cast<const std::array<std::array<unsigned char, 16>, 4>*>(volume.unknown70->unknown28))
				, tetrahedron_count_(volume.unknown70->unknown18Count)
				, visibility_count_(volume.unknown70->unknown28Count)
			{
			}

			std::optional<coefficients> sample(const point& position)
			{
				const auto found = this->find(position);
				const auto& corners = this->tetrahedra_[found.index];

				coefficients result{};
				auto total = 0.0;
				for (auto i = 0u; i < 4; i++)
				{
					const auto weight = found.weights[i] * this->corner_visibility(found, i);
					if (weight <= 0.0)
					{
						continue;
					}

					this->accumulate(corners[i] & 0x7FFFFFFF, weight, result);
					total += weight;
				}

				if (total <= 0.0)
				{
					return {};
				}

				for (auto& value : result)
				{
					value /= total;
				}
				return result;
			}

			coefficients sample_unoccluded(const point& position)
			{
				const auto found = this->find(position);
				coefficients result{};
				for (auto i = 0u; i < 4; i++)
				{
					this->accumulate(this->tetrahedra_[found.index][i] & 0x7FFFFFFF, found.weights[i], result);
				}
				return result;
			}

			void accumulate(const unsigned int index, const double weight, coefficients& result) const
			{
				const auto& probe = this->probes_[index];
				DirectX::PackedVector::XMFLOAT3PK packed(probe.l0);
				DirectX::XMFLOAT3 color;
				DirectX::XMStoreFloat3(&color, DirectX::PackedVector::XMLoadFloat3PK(&packed));
				const std::array<double, 3> l0 = {color.x, color.y, color.z};
				for (auto channel = 0u; channel < 3; channel++)
				{
					result[channel * 9] += l0[channel] * weight;
					for (auto i = 0u; i < 8; i++)
					{
						result[channel * 9 + 1 + i] += l0[channel] * (probe.shRatios[channel][i] * 2.0 / 255.0 - 1.0) * weight;
					}
				}
			}

		private:
			const target::GfxLightGridProbe* probes_;
			const vec3_t* positions_;
			const std::array<unsigned int, 4>* tetrahedra_;
			const std::array<unsigned int, 4>* neighbors_;
			const std::array<std::array<unsigned char, 16>, 4>* visibility_;
			unsigned int tetrahedron_count_;
			unsigned int visibility_count_;
			unsigned int last_ = 0;

			std::array<double, 4> barycentric(const unsigned int index, const point& position) const
			{
				std::array<point, 3> edges;
				point offset;
				const auto& corners = this->tetrahedra_[index];
				const auto& origin = this->positions_[corners[3] & 0x7FFFFFFF];
				for (auto axis = 0u; axis < 3; axis++)
				{
					offset[axis] = position[axis] - origin[axis];
					for (auto i = 0u; i < 3; i++)
					{
						edges[i][axis] = static_cast<double>(this->positions_[corners[i] & 0x7FFFFFFF][axis]) - origin[axis];
					}
				}

				const auto triple = [](const point& a, const point& b, const point& c)
				{
					return a[0] * (b[1] * c[2] - b[2] * c[1])
						- a[1] * (b[0] * c[2] - b[2] * c[0])
						+ a[2] * (b[0] * c[1] - b[1] * c[0]);
				};

				const auto volume = triple(edges[0], edges[1], edges[2]);
				if (volume == 0.0)
				{
					return {0.25, 0.25, 0.25, 0.25};
				}

				std::array<double, 4> result;
				result[0] = triple(offset, edges[1], edges[2]) / volume;
				result[1] = triple(edges[0], offset, edges[2]) / volume;
				result[2] = triple(edges[0], edges[1], offset) / volume;
				result[3] = 1.0 - result[0] - result[1] - result[2];
				return result;
			}

			tetrahedron_sample find(const point& position)
			{
				tetrahedron_sample result{{}, this->last_};
				for (auto step = 0u; step < this->tetrahedron_count_; step++)
				{
					result.weights = this->barycentric(result.index, position);
					const auto lowest = std::ranges::min_element(result.weights);
					const auto next = this->neighbors_[result.index][std::distance(result.weights.begin(), lowest)];
					if (*lowest >= -0.001 || next >= this->tetrahedron_count_)
					{
						break;
					}
					result.index = next;
				}

				this->last_ = result.index;
				auto total = 0.0;
				for (auto& weight : result.weights)
				{
					weight = std::max(weight, 0.0);
					total += weight;
				}
				for (auto& weight : result.weights)
				{
					weight /= total;
				}
				return result;
			}

			double corner_visibility(const tetrahedron_sample& found, const unsigned int corner) const
			{
				if (!(this->tetrahedra_[found.index][corner] & 0x80000000) || found.index >= this->visibility_count_)
				{
					return 1.0;
				}

				constexpr std::array<std::array<unsigned int, 2>, 4> face_axes = {{{1, 3}, {3, 0}, {1, 0}, {1, 0}}};
				const auto distance = std::max(1.0 - found.weights[corner], 0.001);
				const auto u = std::clamp(found.weights[face_axes[corner][0]] / distance, 0.0, 0.999) * 4.0;
				const auto v = std::clamp(found.weights[face_axes[corner][1]] / distance, 0.0, 0.999) * 4.0;
				const auto row = static_cast<int>(u);
				const auto column = static_cast<int>(v);
				auto weight_u = u - row;
				auto weight_v = v - column;

				const auto base = row * (11 - row) / 2 + column;
				auto first = base;
				auto second = base + 5 - row;
				auto third = base + 1;
				if (weight_u + weight_v > 1.0)
				{
					first = second + 1;
					std::swap(second, third);
					weight_u = 1.0 - weight_u;
					weight_v = 1.0 - weight_v;
					std::swap(weight_u, weight_v);
				}

				const auto& distances = this->visibility_[found.index][corner];
				const auto read = [&](const int index)
				{
					return distances[std::min(index, 14)] / 255.0;
				};
				const auto visible = read(second) * weight_u + read(third) * weight_v + read(first) * (1.0 - weight_u - weight_v);
				return std::clamp(found.weights[corner] * 20.0 + 1.0 - (1.0 - visible) * 20.0, 0.0, 1.0);
			}
		};

		target::GfxLightGridProbe pack_probe(const coefficients& values)
		{
			target::GfxLightGridProbe result{};
			const DirectX::XMFLOAT3 color(static_cast<float>(values[0]), static_cast<float>(values[9]), static_cast<float>(values[18]));
			DirectX::PackedVector::XMFLOAT3PK packed;
			DirectX::PackedVector::XMStoreFloat3PK(&packed, DirectX::XMLoadFloat3(&color));
			result.l0 = packed.v;
			for (auto channel = 0u; channel < 3; channel++)
			{
				const auto l0 = values[channel * 9];
				for (auto i = 0u; i < 8; i++)
				{
					const auto ratio = l0 > 0.0 ? values[channel * 9 + 1 + i] / l0 : 0.0;
					result.shRatios[channel][i] = static_cast<unsigned char>(std::lround(std::clamp((ratio + 1.0) * 127.5, 0.0, 255.0)));
				}
			}
			return result;
		}

		using grid_coordinate = std::array<int, 3>;

		class chunk_builder
		{
		public:
			chunk_builder(const GfxLightGridVolume& volume, const chunk_bounds& bounds)
				: bounds_(bounds), sampler_(volume)
			{
				this->unit_ = bounds.cell_size / cell_units;
				const auto positions = reinterpret_cast<const vec3_t*>(volume.unknown70->unknown10);
				for (auto i = 0u; i < volume.unknown70->unknown10Count; i++)
				{
					grid_coordinate cell;
					for (auto axis = 0u; axis < 3; axis++)
					{
						cell[axis] = static_cast<int>(std::floor((positions[i][axis] - bounds.min[axis]) / this->unit_));
					}
					for (auto size = 4; size <= cell_units; size *= 4)
					{
						this->probe_counts_[key(cell, size)]++;
					}
				}
			}

			void build()
			{
				for (auto y = 0u; y < this->bounds_.dim[1]; y++)
				{
					for (auto x = 0u; x < this->bounds_.dim[0]; x++)
					{
						this->top_nodes.push_back({0, static_cast<int>(this->bounds_.dim[2]) - 1, static_cast<unsigned int>(this->roots.size()), 0});
						for (auto z = 0u; z < this->bounds_.dim[2]; z++)
						{
							this->roots.push_back(static_cast<unsigned int>(this->nodes.size()));
							this->add_node({static_cast<int>(x) * cell_units, static_cast<int>(y) * cell_units, static_cast<int>(z) * cell_units}, cell_units);
						}
					}
				}

				for (auto i = 0u; i < this->nodes.size(); i++)
				{
					this->add_children(i);
				}
			}

			std::vector<target::GfxLightGridTopLevelNode> top_nodes;
			std::vector<unsigned int> roots;
			std::vector<target::GfxLightGridInternalNode> nodes;
			std::vector<unsigned int> node_levels;
			std::vector<unsigned int> node_first_probes;
			std::vector<unsigned int> node_probes;
			std::vector<std::array<float, 4>> probe_positions;
			std::vector<target::GfxLightGridProbe> probes;

		private:
			struct node_box
			{
				grid_coordinate origin;
				int size;
			};

			chunk_bounds bounds_;
			volume_sampler sampler_;
			double unit_;
			std::vector<node_box> boxes_;
			std::unordered_map<std::uint64_t, unsigned int> probe_counts_;
			std::unordered_map<std::uint64_t, unsigned int> probe_indices_;

			static std::uint64_t key(const grid_coordinate& cell, const int size)
			{
				auto result = static_cast<std::uint64_t>(size);
				for (const auto value : cell)
				{
					result = (result << 16) | static_cast<std::uint16_t>(size > 0 ? value / size : value);
				}
				return result;
			}

			unsigned int source_probes(const grid_coordinate& origin, const int size) const
			{
				const auto entry = this->probe_counts_.find(key(origin, size));
				return entry == this->probe_counts_.end() ? 0 : entry->second;
			}

			coefficients sample(const point& position, const double spacing)
			{
				if (const auto exact = this->sampler_.sample(position))
				{
					return *exact;
				}

				coefficients result{};
				auto count = 0u;
				for (const auto reach : {0.25, 0.5})
				{
					for (auto i = 0; i < 27; i++)
					{
						const auto offset = spacing * reach;
						const auto near_sample = this->sampler_.sample({position[0] + (i % 3 - 1) * offset,
							position[1] + (i / 3 % 3 - 1) * offset, position[2] + (i / 9 - 1) * offset});
						if (near_sample)
						{
							std::ranges::transform(result, *near_sample, result.begin(), std::plus{});
							count++;
						}
					}
					if (count)
					{
						for (auto& value : result)
						{
							value /= count;
						}
						return result;
					}
				}
				return this->sampler_.sample_unoccluded(position);
			}

			unsigned int add_probe(const grid_coordinate& corner, const int spacing)
			{
				const auto [entry, added] = this->probe_indices_.try_emplace(
					(static_cast<std::uint64_t>(spacing) << 48) | (key(corner, -1) & 0xFFFFFFFFFFFF), static_cast<unsigned int>(this->probes.size()));
				if (added)
				{
					point position;
					for (auto axis = 0u; axis < 3; axis++)
					{
						position[axis] = this->bounds_.min[axis] + corner[axis] * this->unit_;
					}
					const auto distance = spacing * this->unit_;
					this->probes.push_back(pack_probe(this->sample(position, distance)));
					this->probe_positions.push_back({static_cast<float>(position[0]), static_cast<float>(position[1]),
						static_cast<float>(position[2]), static_cast<float>(1.0 / distance)});
				}
				return entry->second;
			}

			void add_node(const grid_coordinate& origin, const int size)
			{
				const auto level = size > 4 || this->source_probes(origin, size) > 27 ? 2u : 1u;
				const auto steps = 1 << level;
				this->boxes_.push_back({origin, size});
				this->nodes.push_back({});
				this->node_levels.push_back(level);
				this->node_first_probes.push_back(static_cast<unsigned int>(this->node_probes.size()));
				for (auto z = 0; z <= steps; z++)
				{
					for (auto y = 0; y <= steps; y++)
					{
						for (auto x = 0; x <= steps; x++)
						{
							const auto spacing = size / steps;
							this->node_probes.push_back(this->add_probe({origin[0] + x * spacing, origin[1] + y * spacing, origin[2] + z * spacing}, spacing));
						}
					}
				}
			}

			void add_children(const unsigned int index)
			{
				const auto box = this->boxes_[index];
				if (box.size <= 4 || this->source_probes(box.origin, box.size) <= (box.size == cell_units ? 8u : 64u))
				{
					return;
				}

				const auto size = box.size / 4;
				for (auto half = 0; half < 2; half++)
				{
					this->nodes[index].firstChild[half] = static_cast<unsigned int>(this->nodes.size());
					for (auto bit = 0; bit < 32; bit++)
					{
						const grid_coordinate origin = {box.origin[0] + (bit & 3) * size, box.origin[1] + ((bit >> 2) & 3) * size,
							box.origin[2] + (half * 2 + (bit >> 4)) * size};
						if (this->source_probes(origin, size))
						{
							this->nodes[index].childMask[half] |= 1u << bit;
							this->add_node(origin, size);
						}
					}
				}
			}
		};

		class blob_builder
		{
		public:
			template <typename T>
			void add(const unsigned int type, const unsigned int stride, const std::vector<T>& values)
			{
				const auto size = values.size() * sizeof(T);
				this->data_.resize((this->data_.size() + 15) & ~static_cast<std::size_t>(15));
				this->pages_.push_back({type, static_cast<unsigned int>(this->data_.size()), stride, static_cast<unsigned int>(size / stride)});
				this->data_.append(reinterpret_cast<const char*>(values.data()), size);
			}

			target::DataBlob build(utils::memory::allocator& allocator)
			{
				this->data_.resize((this->data_.size() + 31) & ~static_cast<std::size_t>(31));
				target::DataBlob result{};
				result.size = static_cast<unsigned int>(this->data_.size());
				result.flags = target::DATA_BLOB_RESIDENT;
				result.layout = static_cast<target::DataBlobLayout>((static_cast<unsigned int>(this->pages_.size()) << 9) | 9u);
				result.bufferPages = allocator.allocate_array<target::GfxDataBlobPage>(this->pages_.size());
				std::ranges::copy(this->pages_, result.bufferPages);
				const auto data = allocator.allocate_array<unsigned char>(this->data_.size());
				std::memcpy(data, this->data_.data(), this->data_.size());
				result.data = data;
				return result;
			}

		private:
			std::vector<target::GfxDataBlobPage> pages_;
			std::string data_;
		};

		void fill_bounding_slabs(const chunk_bounds& bounds, target::GfxLightGridChunkList& list)
		{
			constexpr auto diagonal = 0.577350259f;
			constexpr std::array<std::array<float, 3>, 7> normals = {{
				{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},
				{diagonal, diagonal, diagonal}, {diagonal, -diagonal, diagonal},
				{-diagonal, diagonal, diagonal}, {-diagonal, -diagonal, diagonal},
			}};
			static_assert(normals.size() == std::size(target::GfxLightGridChunkList{}.boundingSlabs));
			for (auto i = 0u; i < normals.size(); i++)
			{
				auto& slab = list.boundingSlabs[i];
				slab[0] = normals[i][0];
				slab[1] = normals[i][1];
				for (auto axis = 0u; axis < 3; axis++)
				{
					const auto low = bounds.min[axis] * normals[i][axis];
					const auto high = bounds.max[axis] * normals[i][axis];
					slab[2] += std::min(low, high);
					slab[3] += std::max(low, high);
				}
			}
		}
	}

	std::optional<chunk_bounds> volume_bounds(const GfxLightGridVolume* volume)
	{
		if (!volume || !volume->unknown60 || !volume->unknown70)
		{
			return {};
		}

		const auto& mesh = *volume->unknown70;
		if (!mesh.unknown10 || !mesh.unknown18 || !mesh.unknown20 || !mesh.unknown18Count || !mesh.unknown10Count)
		{
			return {};
		}

		chunk_bounds result{};
		result.cell_size = 2048.0f;
		const auto positions = reinterpret_cast<const vec3_t*>(mesh.unknown10);
		for (auto axis = 0u; axis < 3; axis++)
		{
			auto low = positions[0][axis];
			auto high = low;
			for (auto i = 1u; i < mesh.unknown10Count; i++)
			{
				low = std::min(low, positions[i][axis]);
				high = std::max(high, positions[i][axis]);
			}
			result.min[axis] = std::floor(low);
			result.dim[axis] = std::max(1u, static_cast<unsigned int>(std::ceil((std::floor(high) - result.min[axis]) / result.cell_size)));
			result.max[axis] = result.min[axis] + static_cast<float>(result.dim[axis]) * result.cell_size;
		}
		return result;
	}

	std::optional<target::GfxWorldFallbackProbe> volume_fallback_probe(const GfxLightGridVolume* volume)
	{
		if (!volume_bounds(volume) || !volume->unknown60Count)
		{
			return {};
		}

		const auto count = std::min<std::size_t>(volume->unknown60Count, volume->unknown70->unknown10Count);
		const std::span positions(reinterpret_cast<const std::array<float, 3>*>(volume->unknown70->unknown10), count);
		const auto [lowest, highest] = std::ranges::minmax(positions | std::views::transform([](const auto& position)
		{
			return position[2];
		}));
		const auto sky_height = highest - (highest - lowest) * 0.05f;

		coefficients sum{};
		auto sky_probes = 0u;
		const volume_sampler sampler(*volume);
		for (auto i = 0u; i < count; i++)
		{
			if (positions[i][2] >= sky_height)
			{
				sampler.accumulate(i, 1.0, sum);
				sky_probes++;
			}
		}

		const auto band1 = std::sqrt(3.0);
		const auto band2 = std::sqrt(15.0) / 2.0;
		const std::array scales = {1.0, band1, band1, band1, band2, band2, std::sqrt(5.0), band2, band2};
		target::GfxWorldFallbackProbe result{};
		for (auto channel = 0u; channel < 3; channel++)
		{
			for (auto i = 0u; i < scales.size(); i++)
			{
				result.sh[channel][i] = DirectX::PackedVector::XMConvertFloatToHalf(
					static_cast<float>(sum[channel * scales.size() + i] / sky_probes * scales[i]));
			}
		}
		std::ranges::fill(result.unknown36, static_cast<unsigned short>(0x3C00));
		return result;
	}

	target::GfxLightGridChunkList* convert_volume(const GfxLightGridVolume* volume, const std::string& zone_name, utils::memory::allocator& allocator)
	{
		const auto bounds = volume_bounds(volume);
		if (!bounds)
		{
			return nullptr;
		}

		chunk_builder builder(*volume, *bounds);
		builder.build();

		std::vector<unsigned short> network(29 * 4);
		network[28 * 4] = 0x3C00; // constant output 1.0

		blob_builder grid;
		grid.add(0x1000800, sizeof(target::GfxLightGridTopLevelNode), builder.top_nodes);
		grid.add(0x1000800, 4, builder.roots);
		grid.add(0x1000800, sizeof(target::GfxLightGridInternalNode), builder.nodes);
		grid.add(0x1000800, 4, builder.node_levels);
		grid.add(0x1000800, 4, builder.node_first_probes);
		grid.add(0x802, 4, builder.node_probes);
		grid.add(0x1400, sizeof(float) * 4, builder.probe_positions);
		grid.add(0x1201, 8, network);

		blob_builder probes;
		probes.add(0x802, sizeof(target::GfxLightGridProbe), builder.probes);

		const auto chunk = allocator.allocate<target::GfxLightGridChunk>();
		std::memcpy(chunk->min, bounds->min, sizeof(chunk->min));
		std::memcpy(chunk->max, bounds->max, sizeof(chunk->max));
		std::memcpy(chunk->dim, bounds->dim, sizeof(chunk->dim));
		chunk->cellSize = bounds->cell_size;
		chunk->topCount = static_cast<unsigned int>(builder.roots.size());
		chunk->internalCount = static_cast<unsigned int>(builder.nodes.size());
		chunk->leafCount = static_cast<unsigned int>(builder.node_probes.size());
		chunk->probeCount = static_cast<unsigned int>(builder.probes.size());
		chunk->brickCount = 1;
		chunk->blob = grid.build(allocator);
		chunk->blobCount = 1;
		chunk->blobs = allocator.allocate_array<target::DataBlob>(1);
		chunk->blobs[0] = probes.build(allocator);

		const auto list = allocator.allocate<target::GfxLightGridChunkList>();
		fill_bounding_slabs(*bounds, *list);
		list->chunkCount = 1;
		list->chunks = allocator.allocate_array<target::GfxLightGridChunk*>(1);
		list->chunks[0] = chunk;
		ZONETOOL_INFO("gfxworldtransientzone \"%s\": %u tetrahedral light grid probes resampled to %u grid probes in %u nodes", zone_name.data(),
			volume->unknown60Count, chunk->probeCount, chunk->internalCount);
		return list;
	}
}
