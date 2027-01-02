#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_data.hpp"

#include <jup/xpak.hpp>

namespace zonetool::jup::converter::t10::terrain_data
{
	namespace target = zonetool::t10;

	namespace
	{
		constexpr auto nodes_per_blob = 20u;
		constexpr auto grid_vertex_count = 33u * 33u;
		constexpr auto grid_triangle_count = 32u * 32u * 2u;
		constexpr auto pages_per_node = 3u;
		constexpr auto no_page = 0xFFFFFFFFu;

		using grid_vertex = std::array<unsigned short, 2>;
		using explicit_vertex = std::array<unsigned short, 4>;

		struct source_buffer
		{
			std::string data;
			const CompressedBufferPage* pages;
			unsigned int node_count;
		};

		struct source_node
		{
			unsigned int level;
			unsigned int x;
			unsigned int y;
			const StTerrainCellEntry* cell;
			std::vector<unsigned short> indices;
			std::vector<grid_vertex> grid_vertices;
			std::vector<explicit_vertex> explicit_vertices;
		};

		std::vector<source_buffer> read_buffers(const StTerrainSurface& surface)
		{
			std::vector<source_buffer> result;
			for (auto i = 0u; i < surface.bufferCount; i++)
			{
				const auto& buffer = surface.buffers[i];
				const auto key = buffer.size | static_cast<std::uint64_t>(buffer.flags) << 32;
				const auto is_resident = (buffer.flags >> 31) != 0;
				auto data = is_resident ? std::optional<std::string>(std::in_place, buffer.data, buffer.size) : zonetool::jup::xpak::read(key);
				if (!data)
				{
					throw std::runtime_error(std::format("terrain vertex buffer {:016X} is not on disk", key));
				}
				result.push_back({std::move(*data), reinterpret_cast<const CompressedBufferPage*>(buffer.blocks), (buffer.blockInfo >> 7) / pages_per_node});
			}
			return result;
		}

		std::pair<unsigned int, unsigned int> get_buffer_location(const unsigned int level, const unsigned int x, const unsigned int y)
		{
			if (level < 2)
			{
				return {level, (y << level) + x};
			}

			const auto block_shift = level - 1;
			const auto block_mask = (1u << block_shift) - 1;
			const auto block = (y >> block_shift) * 2 + (x >> block_shift);
			return {2 + (level - 2) * 4 + block, ((y & block_mask) << block_shift) + (x & block_mask)};
		}

		template <typename T>
		std::vector<T> read_page(const std::string& data, const unsigned int offset, const std::size_t count)
		{
			if (!count)
			{
				return {};
			}
			if (offset > data.size() || data.size() - offset < count * sizeof(T))
			{
				throw std::runtime_error("a terrain vertex page is out of range");
			}
			std::vector<T> result(count);
			std::memcpy(result.data(), data.data() + offset, count * sizeof(T));
			return result;
		}

		void read_geometry(source_node& node, const std::vector<source_buffer>& buffers)
		{
			const auto [buffer_index, node_index] = get_buffer_location(node.level, node.x, node.y);
			if (buffer_index >= buffers.size() || node_index >= buffers[buffer_index].node_count)
			{
				throw std::runtime_error(std::format("terrain node {}:{},{} has no vertex buffer", node.level, node.x, node.y));
			}

			const auto& buffer = buffers[buffer_index];
			const auto& index_page = buffer.pages[node_index * pages_per_node];
			const auto& vertex_page = buffer.pages[node_index * pages_per_node + 1];
			const auto is_grid = (node.cell->flags & ST_TERRAIN_CELL_GRID) != 0;
			const auto stride = is_grid ? sizeof(grid_vertex) : sizeof(explicit_vertex);
			const auto index_count = is_grid ? 0u : node.cell->triangleCount * 3u;
			if (vertex_page.count * vertex_page.stride != node.cell->vertexCount * stride || index_page.count != index_count
				|| (is_grid && (node.cell->vertexCount != grid_vertex_count || node.cell->triangleCount != grid_triangle_count)))
			{
				throw std::runtime_error(std::format("terrain node {}:{},{} does not match its vertex buffer", node.level, node.x, node.y));
			}

			if (is_grid)
			{
				node.grid_vertices = read_page<grid_vertex>(buffer.data, vertex_page.offset, node.cell->vertexCount);
				return;
			}

			node.indices = read_page<unsigned short>(buffer.data, index_page.offset, index_count);
			node.explicit_vertices = read_page<explicit_vertex>(buffer.data, vertex_page.offset, node.cell->vertexCount);
			if (node.cell->flags & ST_TERRAIN_CELL_POSITIONS)
			{
				for (auto& vertex : node.explicit_vertices)
				{
					vertex[2] = vertex[0];
					vertex[3] = vertex[1];
				}
			}
			if (std::ranges::any_of(node.indices, [&](const unsigned short index) { return index >= node.cell->vertexCount; }))
			{
				throw std::runtime_error(std::format("terrain node {}:{},{} has an index out of range", node.level, node.x, node.y));
			}
		}

		void set_bounds(const source_node& node, const StTerrainSurface& surface, target::StTerrainMeshNode& result)
		{
			std::array<unsigned short, 2> minimum{0xFFFF, 0xFFFF};
			std::array<unsigned short, 2> maximum{0, 0};
			const auto add = [&](const unsigned short x, const unsigned short y)
			{
				minimum = {std::min(minimum[0], x), std::min(minimum[1], y)};
				maximum = {std::max(maximum[0], x), std::max(maximum[1], y)};
			};
			for (const auto& vertex : node.grid_vertices)
			{
				add(vertex[0], vertex[1]);
			}
			for (const auto& vertex : node.explicit_vertices)
			{
				add(vertex[0], vertex[1]);
				add(vertex[2], vertex[3]);
			}

			const auto width = surface.halfWidth * 2.0f;
			const auto parent_width = node.level ? width / static_cast<float>(1u << (node.level - 1)) : width * 2.0f;
			const std::array parent{node.x / 2, node.y / 2};
			for (auto axis = 0; axis < 2; axis++)
			{
				const auto origin = static_cast<float>(parent[axis]) * parent_width - surface.halfWidth;
				const auto low = origin + static_cast<float>(minimum[axis]) / 65536.0f * parent_width;
				const auto high = std::min(origin + static_cast<float>(maximum[axis]) / 65536.0f * parent_width, surface.halfWidth);
				result.center[axis] = (low + high) * 0.5f;
				result.halfSize[axis] = (high - low) * 0.5f;

				constexpr auto tolerance = 0.1f;
				const auto& bounds = node.cell->bounds;
				const auto cell_low = bounds.midPoint[axis] - bounds.halfSize[axis] - surface.center[axis];
				const auto cell_high = bounds.midPoint[axis] + bounds.halfSize[axis] - surface.center[axis];
				if (std::abs(cell_low - low) > parent_width * tolerance || std::abs(cell_high - high) > parent_width * tolerance)
				{
					throw std::runtime_error(std::format("terrain node {}:{},{}: the vertices ({} to {}) are not in the cell ({} to {})",
						node.level, node.x, node.y, low, high, cell_low, cell_high));
				}
			}
		}

		class blob_builder
		{
		public:
			void add(const source_node& node, target::StTerrainMeshNode& result)
			{
				result.triangleCount = node.cell->triangleCount;
				result.cutoutTriangleCount = node.cell->cutoutTriangleCount;
				result.vertexCount = node.cell->vertexCount;
				result.hasNoVertices = !node.cell->vertexCount;
				result.isGrid = !node.grid_vertices.empty();
				result.hasIndices = !node.indices.empty();
				result.firstIndex = static_cast<unsigned int>(this->indices_.size());
				result.firstVertex = static_cast<unsigned int>(result.isGrid ? this->grid_vertices_.size() : this->explicit_vertices_.size());
				if (result.isGrid)
				{
					result.firstIndex = 0;
				}
				this->indices_.append_range(node.indices);
				this->grid_vertices_.append_range(node.grid_vertices);
				this->explicit_vertices_.append_range(node.explicit_vertices);
			}

			void build(target::DataBlob& blob, utils::memory::allocator& allocator)
			{
				blob.bufferPages = allocator.allocate_array<target::GfxDataBlobPage>(3);
				this->add_page(blob.bufferPages[0], 0x1040802, this->indices_);
				this->add_page(blob.bufferPages[1], 0x1080802, this->grid_vertices_);
				this->add_page(blob.bufferPages[2], 0x1080802, this->explicit_vertices_);
				this->data_.resize(std::max<std::size_t>((this->data_.size() + 15) & ~static_cast<std::size_t>(15), 16));
				blob.layout = static_cast<target::DataBlobLayout>(0x60D);
				set_resident_data(blob, this->data_, allocator);
				*this = {};
			}

		private:
			template <typename T>
			void add_page(target::GfxDataBlobPage& page, const unsigned int type, const std::vector<T>& values)
			{
				page.type = type;
				page.stride = sizeof(T);
				page.count = static_cast<unsigned int>(values.size());
				page.offset = no_page;
				if (!values.empty())
				{
					this->data_.resize((this->data_.size() + 127) & ~static_cast<std::size_t>(127));
					page.offset = static_cast<unsigned int>(this->data_.size());
					this->data_.append(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(T));
				}
			}

			std::vector<unsigned short> indices_;
			std::vector<grid_vertex> grid_vertices_;
			std::vector<explicit_vertex> explicit_vertices_;
			std::string data_;
		};

		std::vector<source_node> read_nodes(const StTerrainSurface& surface)
		{
			const auto buffers = read_buffers(surface);
			const auto level_count = surface.cellGrid.cellCount;
			std::vector<source_node> result;
			for (auto level = 0u; level < level_count; level++)
			{
				const auto& cells = surface.cellGrid.cells[level_count - 1 - level];
				if (cells.xCount != 1u << level || cells.yCount != 1u << level)
				{
					throw std::runtime_error(std::format("terrain level {} has {}x{} cells", level, cells.xCount, cells.yCount));
				}

				for (auto i = 0u; i < cells.xCount * cells.yCount; i++)
				{
					auto& node = result.emplace_back(source_node{.level = level, .x = i % cells.xCount, .y = i / cells.xCount, .cell = &cells.entries[i]});
					if (node.cell->vertexCount)
					{
						read_geometry(node, buffers);
					}
				}
			}
			return result;
		}

		void convert_high_lod_indices(const StTerrainSurface& source, target::StTerrainSurface& result, utils::memory::allocator& allocator)
		{
			result.highLODVariantCount = 16;
			result.gridVertexCount = grid_vertex_count;
			result.unknown58 = 16;
			result.highLODIndexCount = source.highLODIndexCount * result.highLODVariantCount;
			result.highLODIndices = allocator.allocate_array<unsigned short>(result.highLODIndexCount);
			for (auto i = 0u; i < result.highLODIndexCount; i++)
			{
				const auto variant = i / source.highLODIndexCount;
				result.highLODIndices[i] = static_cast<unsigned short>(source.highLODIndices[i % source.highLODIndexCount] + variant * grid_vertex_count);
			}
		}

		void set_node_buckets(target::StTerrainSurface& result, const unsigned int level_count, utils::memory::allocator& allocator)
		{
			result.unknown30Count = (level_count > 3 ? level_offset(level_count - 3) : 0) + 2;
			result.unknown30 = allocator.allocate_array<unsigned int>(result.unknown30Count);
			std::fill_n(result.unknown30, result.unknown30Count, 0xFFFFFFFF);
			for (auto i = 0u; i < result.unknown18Count; i++)
			{
				const auto bucket = result.unknown18[i].id >> 8;
				result.unknown30[bucket] = std::min(result.unknown30[bucket], i);
				result.unknown30[bucket + 1] = i + 1;
			}
		}

		unsigned int interleave_bits(const unsigned int x, const unsigned int y)
		{
			auto result = 0u;
			for (auto bit = 0u; bit < 16; bit++)
			{
				result |= (x >> bit & 1) << (bit * 2) | (y >> bit & 1) << (bit * 2 + 1);
			}
			return result;
		}

		void set_node_states(target::StTerrainSurface& result, const unsigned int level_count, utils::memory::allocator& allocator)
		{
			constexpr auto single_table_levels = 4u;
			constexpr auto nodes_per_block = 256u;
			constexpr auto empty_state = 3u;
			using state_block = std::array<unsigned int, nodes_per_block * 2 / 32>;
			static_assert(sizeof(state_block) == sizeof(target::StTerrainSurfaceUnknown190));

			result.unknown178BitCount = level_offset(single_table_levels);
			result.unknown178 = allocator.allocate_array<unsigned int>((result.unknown178BitCount * 2 + 31) >> 5);
			result.unknown180.entryCount = level_count > single_table_levels ? level_count - single_table_levels : 0;
			result.unknown180.entries = allocator.allocate_array<target::StTerrainSurfaceUnknown180Entry>(result.unknown180.entryCount);

			std::vector<state_block> mixed_blocks;
			for (auto level = 0u; level < level_count; level++)
			{
				const auto node_count = 1u << (level * 2);
				std::vector<unsigned int> states(node_count);
				for (auto i = 0u; i < node_count; i++)
				{
					const auto is_empty = result.unknown18[level_offset(level) + i].hasNoVertices;
					states[interleave_bits(i & ((1u << level) - 1), i >> level)] = is_empty ? empty_state : 0;
				}

				if (level < single_table_levels)
				{
					for (auto i = 0u; i < node_count; i++)
					{
						const auto bit = (level_offset(level) + i) * 2;
						result.unknown178[bit / 32] |= states[i] << (bit % 32);
					}
					continue;
				}

				auto& entry = result.unknown180.entries[level - single_table_levels];
				entry.count = node_count / nodes_per_block;
				entry.data = allocator.allocate_array<unsigned short>(entry.count);
				for (auto i = 0u; i < entry.count; i++)
				{
					const std::span block(states.data() + i * nodes_per_block, nodes_per_block);
					if (std::ranges::all_of(block, [&](const unsigned int state) { return state == block.front(); }))
					{
						entry.data[i] = block.front() == empty_state ? 0xFFFF : 0xFFFD;
						continue;
					}

					entry.data[i] = static_cast<unsigned short>(mixed_blocks.size());
					auto& bits = mixed_blocks.emplace_back();
					for (auto j = 0u; j < nodes_per_block; j++)
					{
						bits[j / 16] |= block[j] << (j % 16 * 2);
					}
				}
			}

			if (!mixed_blocks.empty())
			{
				result.unknown190Count = static_cast<unsigned int>(mixed_blocks.size());
				result.unknown190 = allocator.allocate_array<target::StTerrainSurfaceUnknown190>(mixed_blocks.size());
				std::memcpy(result.unknown190, mixed_blocks.data(), mixed_blocks.size() * sizeof(state_block));
			}
		}
	}

	void make_empty_nodes(const StTerrainSurface& source, target::StTerrainSurface& result, utils::memory::allocator& allocator)
	{
		const auto level_count = source.cellGrid.cellCount;
		result.nodesPerBlob = nodes_per_blob;
		result.unknown18Count = level_offset(level_count);
		result.unknown18 = allocator.allocate_array<target::StTerrainMeshNode>(result.unknown18Count);
		for (auto i = 0u; i < result.unknown18Count; i++)
		{
			result.unknown18[i].id = i;
			result.unknown18[i].hasNoVertices = true;
		}

		result.blob0Count = (result.unknown18Count + nodes_per_blob - 1) / nodes_per_blob;
		result.blobs0 = allocator.allocate_array<target::DataBlob>(result.blob0Count);
		blob_builder builder;
		for (auto i = 0u; i < result.blob0Count; i++)
		{
			builder.build(result.blobs0[i], allocator);
		}

		set_node_buckets(result, level_count, allocator);
		set_node_states(result, level_count, allocator);
		convert_high_lod_indices(source, result, allocator);
	}

	void convert_nodes(const StTerrainSurface& source, target::StTerrainSurface& result, utils::memory::allocator& allocator)
	{
		const auto nodes = read_nodes(source);
		result.nodesPerBlob = nodes_per_blob;
		result.unknown18Count = static_cast<unsigned int>(nodes.size());
		result.unknown18 = allocator.allocate_array<target::StTerrainMeshNode>(nodes.size());
		result.blob0Count = static_cast<unsigned int>((nodes.size() + nodes_per_blob - 1) / nodes_per_blob);
		result.blobs0 = allocator.allocate_array<target::DataBlob>(result.blob0Count);

		blob_builder builder;
		for (auto i = 0u; i < nodes.size(); i++)
		{
			auto& node = result.unknown18[i];
			node.id = i;
			builder.add(nodes[i], node);
			if (nodes[i].cell->vertexCount)
			{
				set_bounds(nodes[i], source, node);
			}
			if (i % nodes_per_blob == nodes_per_blob - 1 || i + 1 == nodes.size())
			{
				builder.build(result.blobs0[i / nodes_per_blob], allocator);
			}
		}

		set_node_buckets(result, source.cellGrid.cellCount, allocator);
		set_node_states(result, source.cellGrid.cellCount, allocator);
		convert_high_lod_indices(source, result, allocator);
	}
}
