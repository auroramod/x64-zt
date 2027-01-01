#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_heights.hpp"

#include <formats/havok_tagfile.hpp>
#include <jup/xpak.hpp>

namespace zonetool::jup::converter::t10::terrain_heights
{
	using terrain_data::grid;

	namespace
	{
		constexpr auto tile_border = 2u;
		constexpr auto tile_resolution = 128u;
		constexpr auto stored_resolution = tile_resolution + tile_border * 2;
		constexpr auto plane_size = stored_resolution / 2;
		constexpr auto max_collision_distance = 200.0f;
		constexpr auto units_per_havok_unit = 32.0f;

		using plane = grid<float>;
		using tile_level = std::vector<plane>;
		using triangle = std::array<std::array<float, 3>, 3>;

		class bit_reader
		{
		public:
			explicit bit_reader(const std::string_view data)
				: data_(data)
			{
				std::memcpy(&this->bit_count_, data.data(), sizeof(this->bit_count_));
				if (this->bit_count_ > data.size() * 8)
				{
					throw std::runtime_error("a terrain height plane is cut off");
				}
			}

			unsigned int read(const unsigned int count)
			{
				auto result = 0u;
				for (auto i = 0u; i < count; i++, this->position_++)
				{
					if (this->position_ >= this->bit_count_)
					{
						throw std::runtime_error("a terrain height plane is too short");
					}
					result |= (static_cast<unsigned char>(this->data_[this->position_ / 8]) >> (this->position_ % 8) & 1u) << i;
				}
				return result;
			}

			int read_number()
			{
				return static_cast<int>(this->read(this->read(5)));
			}

			unsigned int remaining() const
			{
				return this->bit_count_ - this->position_;
			}

		private:
			std::string_view data_;
			unsigned int bit_count_{};
			unsigned int position_ = 64;
		};

		plane read_residuals(const std::string_view data)
		{
			constexpr auto max_ignored_residual = 8;

			bit_reader reader(data);
			const auto value_count = static_cast<unsigned int>(reader.read_number());
			reader.read(2);

			std::vector<int> values = {-reader.read_number()};
			while (values.size() < value_count)
			{
				values.push_back(values.back() + reader.read_number() + 1);
			}

			plane result{.width = plane_size, .values = std::vector(plane_size * plane_size, 0.0f)};
			const auto index_size = value_count > 1 ? std::bit_ceil(static_cast<unsigned int>(std::bit_width(value_count - 1))) : 1u;
			if (reader.remaining() != index_size * result.values.size())
			{
				if (std::max(std::abs(values.front()), std::abs(values.back())) > max_ignored_residual)
				{
					throw std::runtime_error("a terrain height plane has an unknown layout");
				}
				return result; // TODO: sparse planes
			}

			for (auto& value : result.values)
			{
				value = static_cast<float>(values.at(reader.read(index_size)));
			}
			return result;
		}

		float interpolate(const plane& source, const std::ptrdiff_t x, const std::ptrdiff_t y, const std::ptrdiff_t step_x, const std::ptrdiff_t step_y)
		{
			const auto at = [&](const std::ptrdiff_t step) { return source.at(x + step_x * step, y + step_y * step); };
			return (9.0f * (at(0) + at(1)) - at(-1) - at(2)) / 16.0f;
		}

		template <typename Callback>
		plane make_plane(const std::size_t width, const Callback& callback)
		{
			plane result{.width = width};
			result.values.reserve(width * width);
			for (std::ptrdiff_t y = 0; y < static_cast<std::ptrdiff_t>(width); y++)
			{
				for (std::ptrdiff_t x = 0; x < static_cast<std::ptrdiff_t>(width); x++)
				{
					result.values.push_back(callback(x, y));
				}
			}
			return result;
		}

		plane expand_tile(const plane& parent, const unsigned int quadrant, const std::array<plane, 4>& residuals)
		{
			const auto left = static_cast<std::ptrdiff_t>(quadrant & 1) * tile_resolution / 2 + 1;
			const auto top = static_cast<std::ptrdiff_t>(quadrant >> 1) * tile_resolution / 2 + 1;
			const auto predict = [&](const std::ptrdiff_t x, const std::ptrdiff_t y, const float side_x, const float side_y)
			{
				const auto column = left + x, row = top + y;
				return parent.at(column, row) + (side_x * (parent.at(column + 1, row) - parent.at(column - 1, row))
					+ side_y * (parent.at(column, row + 1) - parent.at(column, row - 1))) / 8.0f;
			};

			const auto corners = make_plane(plane_size, [&](const auto x, const auto y) { return predict(x, y, -1.0f, -1.0f) + residuals[0].at(x, y); });
			const auto rights = make_plane(plane_size, [&](const auto x, const auto y) { return interpolate(corners, x, y, 1, 0); });
			const auto diagonals = make_plane(plane_size, [&](const auto x, const auto y)
			{
				const auto mirrored = 2.0f * parent.at(left + x, top + y) - corners.at(x, y);
				return (interpolate(rights, x, y, 0, 1) + mirrored) * 0.5f + residuals[1].at(x, y);
			});

			return make_plane(stored_resolution, [&](const auto x, const auto y)
			{
				const auto column = x / 2, row = y / 2;
				const auto corner = corners.at(column, row), diagonal = diagonals.at(column, row);
				const auto right = (rights.at(column, row) + predict(column, row, 1.0f, -1.0f)) * 0.5f + residuals[2].at(column, row);
				if (y % 2 == 0)
				{
					return x % 2 ? right : corner;
				}
				return x % 2 ? diagonal : 4.0f * parent.at(left + column, top + row) - corner - diagonal - right + residuals[3].at(column, row);
			});
		}

		std::string read_stream(const SndAssetData& source)
		{
			return source.flags >> 31 ? std::string(reinterpret_cast<const char*>(source.data), source.size)
				: zonetool::jup::xpak::read(source.size | static_cast<std::uint64_t>(source.flags) << 32).value_or("");
		}

		constexpr std::size_t get_header_size(const unsigned int tile_count)
		{
			return 24 + tile_count * std::size_t{16};
		}

		tile_level read_root(const VHMTile& level)
		{
			const auto data = read_stream(level.data[0]);
			constexpr auto header_size = get_header_size(1);
			if (level.tilesPerStream != 1 || level.size != 1 || data.size() < header_size + stored_resolution * stored_resolution * sizeof(unsigned short))
			{
				throw std::runtime_error("the root terrain height tile has an unknown layout");
			}

			const auto* pixels = reinterpret_cast<const unsigned short*>(data.data() + header_size);
			return {make_plane(stored_resolution, [&](const auto x, const auto y) { return static_cast<float>(pixels[y * stored_resolution + x]); })};
		}

		tile_level read_level(const VHMTile& level, const tile_level& parents)
		{
			const auto tiles_per_side = level.tilesPerStream * level.size;
			if (parents.size() * 4 != tiles_per_side * tiles_per_side)
			{
				throw std::runtime_error("the terrain height levels do not match");
			}

			tile_level result(tiles_per_side * tiles_per_side);
			for (auto stream = 0u; stream < level.size * level.size; stream++)
			{
				const auto data = read_stream(level.data[stream]);
				const auto tile_count = level.tilesPerStream * level.tilesPerStream;
				const auto read = [&]<typename T>(T& value, const std::size_t offset)
				{
					if (offset + sizeof(T) > data.size())
					{
						throw std::runtime_error(std::format("terrain height stream {} is not on disk or is cut off", stream));
					}
					std::memcpy(&value, data.data() + offset, sizeof(T));
				};

				std::uint64_t stored_count{};
				read(stored_count, 8);
				if (stored_count != tile_count)
				{
					throw std::runtime_error(std::format("terrain height stream {} has {} tiles", stream, stored_count));
				}

				auto offset = get_header_size(tile_count);
				for (auto tile = 0u; tile < tile_count; tile++)
				{
					std::uint64_t tile_size{};
					read(tile_size, 24 + tile * std::size_t{16});
					std::array<unsigned short, 4> sizes{};
					read(sizes, offset);

					std::array<plane, 4> residuals;
					auto plane_offset = offset + sizeof(sizes);
					for (auto i = 0u; i < sizes.size(); i++)
					{
						std::uint64_t header{};
						read(header, plane_offset);
						residuals[i] = read_residuals(std::string_view(data).substr(plane_offset, sizes[i]));
						plane_offset += sizes[i];
					}
					offset += tile_size;

					const auto x = stream % level.size * level.tilesPerStream + tile % level.tilesPerStream;
					const auto y = stream / level.size * level.tilesPerStream + tile / level.tilesPerStream;
					result[y * tiles_per_side + x] = expand_tile(parents[y / 2 * (tiles_per_side / 2) + x / 2], x % 2 + y % 2 * 2, residuals);
				}
			}
			return result;
		}

		plane merge_tiles(const tile_level& tiles, const unsigned int cell_count)
		{
			const auto tiles_per_side = cell_count / tile_resolution;
			return make_plane(cell_count + 1, [&](const auto x, const auto y)
			{
				const auto column = std::min(static_cast<unsigned int>(x) / tile_resolution, tiles_per_side - 1);
				const auto row = std::min(static_cast<unsigned int>(y) / tile_resolution, tiles_per_side - 1);
				return tiles[row * tiles_per_side + column].at(x - column * tile_resolution + tile_border, y - row * tile_resolution + tile_border);
			});
		}

		template <typename T>
		std::span<const T> read_array(const std::string_view data, const hkRelArrayView& array)
		{
			const auto offset = reinterpret_cast<const char*>(&array) - data.data() + array.offset;
			if (offset < 0 || array.size < 0 || offset + array.size * sizeof(T) > data.size())
			{
				throw std::runtime_error("a collision mesh array is outside of its data");
			}
			return {reinterpret_cast<const T*>(data.data() + offset), static_cast<std::size_t>(array.size)};
		}

		void add_mesh(const std::string_view data, const hknpMeshShape& shape, std::vector<triangle>& result)
		{
			for (const auto& section : read_array<hknpMeshShapeGeometrySection>(data, shape.geometrySections))
			{
				const auto vertices = read_array<hknpMeshShapeVertex16_3>(data, section.vertexBuffer);
				const auto get_position = [&](const unsigned char index)
				{
					const auto& vertex = vertices[index];
					const std::array<unsigned short, 3> values = {vertex.x, vertex.y, vertex.z};
					std::array<float, 3> position{};
					for (auto axis = 0u; axis < position.size(); axis++)
					{
						position[axis] = static_cast<float>(section.sectionOffset[axis] + values[axis]) * shape.bitScale16Inv[axis] * units_per_havok_unit;
					}
					return position;
				};

				for (const auto& primitive : read_array<hknpMeshShapePrimitive>(data, section.primitives))
				{
					if (std::max({primitive.aId, primitive.bId, primitive.cId, primitive.dId}) >= vertices.size())
					{
						throw std::runtime_error("a collision mesh index is outside of its vertices");
					}

					result.push_back({get_position(primitive.aId), get_position(primitive.bId), get_position(primitive.cId)});
					if (primitive.cId != primitive.dId)
					{
						result.push_back({get_position(primitive.aId), get_position(primitive.cId), get_position(primitive.dId)});
					}
				}
			}
		}

		std::vector<triangle> read_collision()
		{
			std::vector<triangle> result;
			db_enum_assets(ASSET_TYPE_VTM_SURFACEMAPSDATA, [&](void* header)
			{
				const auto* tile = static_cast<const VtmSurfaceMapsData*>(header);
				if (!tile->unknown50 || !tile->unknown50Size)
				{
					return;
				}

				const havok::tagfile::file file({reinterpret_cast<const char*>(tile->unknown50), tile->unknown50Size});
				for (const auto& item : file.items())
				{
					if (item.count == 1 && item.offset + sizeof(hknpMeshShape) <= file.data().size() && file.type(item.type).name == "hknpMeshShape")
					{
						add_mesh(file.data(), *reinterpret_cast<const hknpMeshShape*>(file.data().data() + item.offset), result);
					}
				}
			});
			return result;
		}

		void snap_to_collision(const VHMData& source, plane& heights)
		{
			constexpr auto edge_tolerance = 0.01f;

			const auto count = static_cast<std::ptrdiff_t>(heights.width) - 1;
			const auto cell_size = source.halfSize[0] * 2.0f / count;
			const auto left = source.center[0] - source.halfSize[0], top = source.center[1] - source.halfSize[1];
			const auto steps_per_unit = 65535.0f / source.layer.heightScale;
			const auto predicted = heights;
			std::vector distances(heights.values.size(), max_collision_distance * steps_per_unit);

			for (const auto& points : read_collision())
			{
				std::array<std::array<float, 3>, 3> corners{};
				for (auto i = 0u; i < corners.size(); i++)
				{
					corners[i] = {(points[i][0] - left) / cell_size, (points[i][1] - top) / cell_size, (points[i][2] - source.minHeight) * steps_per_unit};
				}

				const auto& [a, b, c] = corners;
				const auto area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
				if (std::abs(area) < 0.000001f)
				{
					continue;
				}

				const auto get_range = [&](const unsigned int axis)
				{
					const auto [minimum, maximum] = std::minmax({a[axis], b[axis], c[axis]});
					return std::pair(std::max<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(std::ceil(minimum - edge_tolerance)), 0),
						std::min(static_cast<std::ptrdiff_t>(std::floor(maximum + edge_tolerance)), count));
				};

				const auto [first_column, last_column] = get_range(0);
				const auto [first_row, last_row] = get_range(1);
				for (auto y = first_row; y <= last_row; y++)
				{
					for (auto x = first_column; x <= last_column; x++)
					{
						const auto offset_x = x - a[0], offset_y = y - a[1];
						const auto second = (offset_x * (c[1] - a[1]) - offset_y * (c[0] - a[0])) / area;
						const auto third = ((b[0] - a[0]) * offset_y - (b[1] - a[1]) * offset_x) / area;
						if (second < -edge_tolerance || third < -edge_tolerance || second + third > 1.0f + edge_tolerance)
						{
							continue;
						}

						const auto index = y * heights.width + x;
						const auto height = a[2] + second * (b[2] - a[2]) + third * (c[2] - a[2]);
						const auto distance = std::abs(height - predicted.values[index]);
						if (distance < distances[index])
						{
							distances[index] = distance;
							heights.values[index] = height;
						}
					}
				}
			}
		}
	}

	grid<unsigned short> read(const StTerrain* asset, const StTerrainSurface& surface)
	{
		const auto* source = static_cast<const VHMData*>(db_find_asset(ASSET_TYPE_VHMDATA, xhash_name(asset->name)));
		const auto cell_count = static_cast<unsigned int>(std::lround(surface.halfWidth * 2.0f / surface.texelSize));
		if (!source || !source->layer.tileCount || source->width != cell_count + 1 || source->height != cell_count + 1 || source->tileResolution != tile_resolution)
		{
			throw std::runtime_error("the terrain has no height tiles of its size");
		}

		auto tiles = read_root(source->layer.tiles[0]);
		for (auto i = 1u; i < source->layer.tileCount; i++)
		{
			tiles = read_level(source->layer.tiles[i], tiles);
		}

		if (tiles.size() * tile_resolution * tile_resolution != static_cast<std::size_t>(cell_count) * cell_count)
		{
			throw std::runtime_error("the finest height tiles do not cover the terrain");
		}

		auto heights = merge_tiles(tiles, cell_count);
		snap_to_collision(*source, heights); // TODO: exact tile prediction

		grid<unsigned short> result{.width = heights.width};
		const auto offset = surface.center[2] + surface.heightOffset;
		for (const auto value : heights.values)
		{
			const auto height = source->minHeight + value / 65535.0f * source->layer.heightScale;
			result.values.push_back(static_cast<unsigned short>(std::clamp(std::lround((height - offset) / surface.heightScale * 65535.0f), 0l, 65535l)));
		}
		return result;
	}
}
