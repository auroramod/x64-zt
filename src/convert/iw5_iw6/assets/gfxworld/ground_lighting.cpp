#include <std_include.hpp>
#include "ground_lighting.hpp"

#include <formats/lighting/lightgrid/tree.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace gfxworld
	{
		namespace
		{
			constexpr float cell_size[] = {32.0f, 32.0f, 64.0f};
			constexpr float grid_offset = 131072.0f;
			constexpr int light_grid_contents = CONTENTS_SOLID | CONTENTS_CLIPSHOT;
			constexpr unsigned int ambient_directions[] = {0, 3, 12, 15, 40, 43, 52, 55}; // iw5mp 0x69B430

			float dot(const float* a, const float* b)
			{
				return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
			}

			std::array<float, 3> cross(const std::array<float, 3>& a, const std::array<float, 3>& b)
			{
				return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
			}

			std::array<float, 3> subtract(const float* a, const float* b)
			{
				return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
			}

			bool can_influence(const ComPrimaryLight& light, const float point[3]) // iw5mp 0x546810
			{
				if (light.type == GFX_LIGHT_TYPE_DIR)
				{
					return true;
				}

				const auto offset = subtract(light.origin, point);
				const auto distance_squared = dot(offset.data(), offset.data());
				if (distance_squared > light.radius * light.radius)
				{
					return false;
				}

				if (light.type == GFX_LIGHT_TYPE_OMNI || light.rotationLimit <= -light.cosHalfFovOuter)
				{
					return true;
				}

				const auto cosine = light.cosHalfFovOuter * light.rotationLimit
					- std::sqrt((1.0f - light.cosHalfFovOuter * light.cosHalfFovOuter) * (1.0f - light.rotationLimit * light.rotationLimit));
				return dot(light.dir, offset.data()) >= cosine * std::sqrt(distance_squared);
			}
		}

		sight_trace::sight_trace(const clipMap_t* clip_map)
			: clip_map_(clip_map)
		{
			std::vector<bool> reached_brushes(clip_map->info.numBrushes);
			std::vector<bool> reached_trees(clip_map->aabbTreeCount);
			for (auto i = 0u; i < clip_map->numLeafs; i++)
			{
				const auto& leaf = clip_map->leafs[i];
				if (leaf.leafBrushNode && (leaf.brushContents & light_grid_contents))
				{
					this->collect_brushes(&clip_map->info.leafbrushNodes[leaf.leafBrushNode], reached_brushes);
				}

				for (auto j = 0; j < leaf.collAabbCount && (leaf.terrainContents & light_grid_contents); j++)
				{
					const auto index = leaf.firstCollAabbIndex + j;
					const auto& tree = clip_map->aabbTrees[index];
					if (!reached_trees[index] && (clip_map->info.materials[tree.materialIndex].contents & light_grid_contents))
					{
						reached_trees[index] = true;
						this->trees_.emplace_back(&tree);
					}
				}
			}
		}

		void sight_trace::collect_brushes(const cLeafBrushNode_s* node, std::vector<bool>& reached)
		{
			for (auto i = 0; i < node->leafBrushCount; i++)
			{
				const auto index = node->data.leaf.brushes[i];
				if (!reached[index] && (this->clip_map_->info.brushContents[index] & light_grid_contents))
				{
					reached[index] = true;
					this->brushes_.emplace_back(index);
				}
			}

			if (node->leafBrushCount > 0)
			{
				return;
			}

			if (node->leafBrushCount < 0)
			{
				this->collect_brushes(node + 1, reached);
			}

			this->collect_brushes(node + node->data.children.childOffset[0], reached);
			this->collect_brushes(node + node->data.children.childOffset[1], reached);
		}

		bool sight_trace::is_blocked(const float start[3], const float end[3]) const
		{
			segment line{.start = start};
			for (auto i = 0; i < 3; i++)
			{
				line.delta[i] = end[i] - start[i];
				line.mins[i] = std::min(start[i], end[i]);
				line.maxs[i] = std::max(start[i], end[i]);
			}

			return std::ranges::any_of(this->brushes_, [&](const unsigned short index) { return this->is_blocked_by_brush(line, index); })
				|| std::ranges::any_of(this->trees_, [&](const CollisionAabbTree* tree) { return this->is_blocked_by_tree(line, *tree); });
		}

		bool sight_trace::is_blocked_by_brush(const segment& line, const unsigned short index) const
		{
			auto enter = 0.0f;
			auto leave = 1.0f;
			const auto clip = [&](const float start_distance, const float end_distance)
			{
				if (start_distance > 0.0f && end_distance > 0.0f)
				{
					return false;
				}

				if (start_distance > 0.0f)
				{
					enter = std::max(enter, start_distance / (start_distance - end_distance));
				}
				else if (end_distance > 0.0f)
				{
					leave = std::min(leave, start_distance / (start_distance - end_distance));
				}
				return enter < leave;
			};

			const auto& bounds = this->clip_map_->info.brushBounds[index];
			for (auto i = 0; i < 3; i++)
			{
				const auto start = line.start[i] - bounds.midPoint[i];
				const auto end = start + line.delta[i];
				if (!clip(start - bounds.halfSize[i], end - bounds.halfSize[i]) || !clip(-start - bounds.halfSize[i], -end - bounds.halfSize[i]))
				{
					return false;
				}
			}

			const auto& brush = this->clip_map_->info.brushes[index];
			for (auto i = 0; i < brush.numsides; i++)
			{
				const auto plane = brush.sides[i].plane.get();
				const auto distance = dot(plane->normal, line.start) - plane->dist;
				if (!clip(distance, distance + dot(plane->normal, line.delta)))
				{
					return false;
				}
			}
			return true;
		}

		bool sight_trace::is_blocked_by_tree(const segment& line, const CollisionAabbTree& tree) const
		{
			for (auto i = 0; i < 3; i++)
			{
				if (line.mins[i] > tree.midPoint[i] + tree.halfSize[i] || line.maxs[i] < tree.midPoint[i] - tree.halfSize[i])
				{
					return false;
				}
			}

			for (auto i = 0; i < tree.childCount; i++)
			{
				if (this->is_blocked_by_tree(line, this->clip_map_->aabbTrees[tree.u.firstChildIndex + i]))
				{
					return true;
				}
			}

			if (tree.childCount)
			{
				return false;
			}

			const auto& partition = this->clip_map_->partitions[tree.u.partitionIndex];
			const auto* verts = &this->clip_map_->verts[1024 * partition.firstVertSegment];
			for (auto i = 0; i < partition.triCount; i++)
			{
				if (this->is_blocked_by_triangle(line, verts, &this->clip_map_->triIndices[3 * (partition.firstTri + i)]))
				{
					return true;
				}
			}
			return false;
		}

		bool sight_trace::is_blocked_by_triangle(const segment& line, const vec3_t* verts, const unsigned short* indices) const // iw6mp 0x1403EBFF0
		{
			const auto* a = verts[indices[0]];
			const auto ab = subtract(a, verts[indices[1]]);
			const auto ac = subtract(a, verts[indices[2]]);
			const auto normal = cross(ac, ab);

			const auto facing = dot(normal.data(), line.delta);
			const auto offset = subtract(a, line.start);
			const auto distance = dot(normal.data(), offset.data());
			if (facing >= 0.0f || distance > 0.0f || distance <= facing)
			{
				return false;
			}

			const auto side = cross({line.delta[0], line.delta[1], line.delta[2]}, offset);
			const auto u = dot(side.data(), ab.data());
			const auto v = -dot(side.data(), ac.data());
			return u <= 0.0f && v <= 0.0f && u + v >= facing;
		}

		ground_lighting::ground_lighting(const GfxWorld* world, const clipMap_t* clip_map, const ComWorld* com_world)
			: world_(world)
			, com_world_(com_world)
			, trace_(clip_map)
		{
			const auto& grid = world->lightGrid;
			for (const auto& cell : lightgrid_tree::enumerate_row_data(grid.mins, grid.maxs, grid.rowAxis, grid.colAxis, grid.rowDataStart, grid.rawRowData))
			{
				if (cell.entry_index < grid.entryCount && grid.entries[cell.entry_index].colorsIndex < grid.colorCount)
				{
					this->cells_[{cell.pos[0], cell.pos[1], cell.pos[2]}] = &grid.entries[cell.entry_index];
				}
			}
		}

		bool ground_lighting::is_sun(const unsigned char primary_light) const
		{
			return primary_light >= 256 - this->world_->lastSunPrimaryLightIndex;
		}

		bool ground_lighting::is_corner_visible(const corner& corner, const float origin[3]) const // iw5mp 0x69C7A0
		{
			const auto direction = subtract(origin, corner.origin);
			const auto length = std::sqrt(dot(direction.data(), direction.data()));
			const auto scale = length > 0.0f ? 0.01f / length : 0.0f;
			const float end[] = {corner.origin[0] + direction[0] * scale, corner.origin[1] + direction[1] * scale, corner.origin[2] + direction[2] * scale};
			return !this->trace_.is_blocked(origin, end);
		}

		bool ground_lighting::is_better_light(const unsigned char current, const unsigned char candidate, const float current_weight, const float weight) const
		{
			if (!current)
			{
				return true;
			}
			return candidate && (this->is_sun(current) || (!this->is_sun(candidate) && weight > current_weight));
		}

		std::array<ground_lighting::corner, 8> ground_lighting::find_corners(const cell_position& base, const float origin[3]) const
		{
			const auto& grid = this->world_->lightGrid;
			std::array<corner, 8> corners{};
			for (auto i = 0u; i < corners.size(); i++)
			{
				cell_position offset{};
				offset[grid.rowAxis] = i >> 2;
				offset[grid.colAxis] = (i >> 1) & 1;
				offset[2] = i & 1;

				auto& corner = corners[i];
				corner.weight = 1.0f;
				for (auto axis = 0; axis < 3; axis++)
				{
					const auto fraction = (origin[axis] + grid_offset) / cell_size[axis] - static_cast<float>(base[axis]);
					corner.weight *= offset[axis] ? fraction : 1.0f - fraction;
					corner.origin[axis] = static_cast<float>(base[axis] + offset[axis]) * cell_size[axis] - grid_offset;
				}

				const auto cell = this->cells_.find({base[0] + offset[0], base[1] + offset[1], base[2] + offset[2]});
				corner.entry = cell != this->cells_.end() && corner.weight >= 0.001f ? cell->second : nullptr;
			}
			return corners;
		}

		unsigned int ground_lighting::select_light(std::array<corner, 8>& corners, const float origin[3], const unsigned char primary_light) const // iw5mp 0x69C8E0
		{
			unsigned char light{};
			auto light_weight = 0.0f;
			auto has_visible_corner = false;
			for (auto i = 0u; i < corners.size(); i++)
			{
				auto& corner = corners[i];
				if (!corner.entry)
				{
					continue;
				}

				const auto is_visible = !((corner.entry->needsTrace >> i) & 1) || this->is_corner_visible(corner, origin);
				if (!is_visible && has_visible_corner)
				{
					corner.entry = nullptr;
					continue;
				}

				if (is_visible && !has_visible_corner)
				{
					std::for_each(corners.begin(), corners.begin() + i, [](auto& blocked) { blocked.entry = nullptr; });
					has_visible_corner = true;
					light = 0;
				}

				if (this->is_better_light(light, corner.entry->primaryLightIndex, light_weight, corner.weight))
				{
					light = corner.entry->primaryLightIndex;
					light_weight = corner.weight;
				}
			}

			const auto last_sun = this->world_->lastSunPrimaryLightIndex;
			if (this->is_sun(light))
			{
				return last_sun + light - 255;
			}
			return this->world_->lightGrid.hasLightRegions && (!light || light > last_sun) ? primary_light : light;
		}

		float ground_lighting::get_light_visibility(const std::array<corner, 8>& corners, const unsigned int light) const // iw5mp 0x69CE30
		{
			if (!light || light >= this->com_world_->primaryLightCount)
			{
				return 0.0f;
			}

			auto visible = 0.0f;
			auto occluded = 0.0f;
			for (const auto& corner : corners)
			{
				if (!corner.entry)
				{
					continue;
				}

				const auto corner_light = corner.entry->primaryLightIndex;
				if (corner_light == light)
				{
					visible += corner.weight;
				}
				else if ((!corner_light || this->is_sun(corner_light)) && can_influence(this->com_world_->primaryLights[light], corner.origin))
				{
					occluded += corner.weight;
				}
			}
			return visible > 0.0f ? visible / (visible + occluded) : 0.0f;
		}

		unsigned int ground_lighting::find_default_color(const cell_position& base) const // iw5mp 0x69C3E0
		{
			const auto& grid = this->world_->lightGrid;
			for (auto i = 0u; i < 2 && !grid.useSkyForLowZ; i++)
			{
				const auto row_index = base[grid.rowAxis] + i - grid.mins[grid.rowAxis];
				if (row_index > static_cast<unsigned int>(grid.maxs[grid.rowAxis] - grid.mins[grid.rowAxis]) || grid.rowDataStart[row_index] == 0xFFFF)
				{
					continue;
				}

				const auto* row = reinterpret_cast<const GfxLightGridRow*>(&grid.rawRowData[4 * grid.rowDataStart[row_index]]);
				if (base[grid.colAxis] - row->colStart + 1 <= row->colCount && base[2] + 1 < row->zStart)
				{
					return 0;
				}
			}
			return 1;
		}

		GfxColor ground_lighting::sample(const float origin[3], const unsigned char primary_light) const
		{
			cell_position base{};
			for (auto i = 0; i < 3; i++)
			{
				base[i] = static_cast<unsigned int>((std::floor(origin[i]) + grid_offset) / cell_size[i]);
			}

			auto corners = this->find_corners(base, origin);
			const auto light = this->select_light(corners, origin, primary_light);
			auto light_visibility = this->get_light_visibility(corners, light);

			std::array<float, 3> color{};
			auto total_weight = 0.0f;
			const auto add_color = [&](const unsigned int index, const float weight)
			{
				total_weight += weight;
				for (const auto direction : ambient_directions)
				{
					for (auto i = 0; i < 3; i++)
					{
						color[i] += weight * static_cast<float>(this->world_->lightGrid.colors[index].rgb[direction][i]);
					}
				}
			};

			for (const auto& corner : corners)
			{
				if (corner.entry)
				{
					add_color(corner.entry->colorsIndex, corner.weight);
				}
			}

			if (total_weight == 0.0f)
			{
				add_color(this->find_default_color(base), 1.0f);
				light_visibility = 1.0f;
			}

			GfxColor result{};
			for (auto i = 0; i < 3; i++)
			{
				result.array[i] = static_cast<unsigned char>(color[i] / (total_weight * std::size(ambient_directions)) + 0.5f);
			}
			result.array[3] = static_cast<unsigned char>(light_visibility * 255.0f + 0.5f);
			return result;
		}

		void ground_lighting::unpack(const GfxColor& color, const unsigned char primary_light, float (&result)[4]) const // iw5mp 0x6768E0
		{
			for (auto i = 0; i < 3; i++)
			{
				const auto value = static_cast<float>(color.array[i]) * 2.0f / 255.0f;
				result[i] = value * value;
			}

			const auto& light = this->com_world_->primaryLights[primary_light];
			const auto light_weight = light.type == GFX_LIGHT_TYPE_DIR ? std::max(light.dir[2], 0.0f) : 0.25f; // iw6 0x140637C55
			result[3] = static_cast<float>(color.array[3]) * light_weight / 255.0f;
		}
	}
}
