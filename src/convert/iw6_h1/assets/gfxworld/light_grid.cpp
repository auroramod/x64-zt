#include <std_include.hpp>
#include "light_grid.hpp"

#include <formats/lighting/light_grid.hpp>
#include <formats/maps/mapents.hpp>

#include <xsk/gsc/engine/iw6_pc.hpp>

namespace zonetool::iw6::converter::h1::gfxworld
{
	namespace
	{
		using cell_position = std::array<unsigned short, 3>;

		bool is_sun_env(const ComWorld* com_world, const unsigned int light_env)
		{
			if (light_env >= com_world->primaryLightEnvCount)
			{
				return false;
			}

			const auto& env = com_world->primaryLightEnvs[light_env];
			return std::any_of(env.primaryLightIndices, env.primaryLightIndices + env.numIndices, [&](const unsigned short index)
			{
				return index < com_world->primaryLightCount && com_world->primaryLights[index].type == zonetool::h1::GFX_LIGHT_TYPE_DIR;
			});
		}

		std::optional<unsigned short> find_blocked_sun_env(const ComWorld* com_world)
		{
			for (auto i = 0u; i < com_world->primaryLightEnvCount; i++)
			{
				const auto& env = com_world->primaryLightEnvs[i];
				if (env.numIndices == 1 && env.primaryLightIndices[0] == 0x7FF) // h1 0x6D5240
				{
					return static_cast<unsigned short>(i);
				}
			}

			return {};
		}

		std::vector<std::array<float, 3>> get_light_origins(const MapEnts* map_ents)
		{
			const std::string entity_string{map_ents->entityString, static_cast<std::size_t>(map_ents->numEntityChars)};
			const auto list = ::mapents::parse(entity_string, [](const std::uint32_t id)
			{
				return gsc_context().token_name(id);
			});

			std::vector<std::array<float, 3>> origins;
			for (const auto& entity : list.entities)
			{
				std::array<float, 3> origin{};
				if (std::sscanf(entity.get("ltorigin").data(), "%f %f %f", &origin[0], &origin[1], &origin[2]) == 3)
				{
					origins.emplace_back(origin);
				}
			}

			return origins;
		}

		std::vector<cell_position> find_corners(const std::array<float, 3>& origin)
		{
			const std::array<float, 3> cell_size{32.0f, 32.0f, 64.0f};

			std::vector<cell_position> corners;
			for (auto corner = 0u; corner < 8; corner++)
			{
				cell_position position{};
				auto weight = 1.0f;
				for (auto axis = 0u; axis < 3; axis++)
				{
					const auto grid_origin = (origin[axis] + 131072.0f) / cell_size[axis];
					const auto base = std::floor(grid_origin);
					const auto offset = (corner >> axis) & 1;
					position[axis] = static_cast<unsigned short>(static_cast<unsigned int>(base) + offset);
					weight *= offset ? grid_origin - base : 1.0f - (grid_origin - base);
				}

				if (weight >= 0.001f)
				{
					corners.emplace_back(position);
				}
			}

			return corners;
		}

		std::set<cell_position> find_blocked_cells(const light_grid::tree_view& tree, const ComWorld* com_world, const MapEnts* map_ents)
		{
			std::set<cell_position> blocked_cells;
			for (const auto& origin : get_light_origins(map_ents))
			{
				auto is_sunlit = false;
				std::vector<cell_position> unlit_corners;
				for (const auto& corner : find_corners(origin))
				{
					light_grid::voxel voxel{};
					if (!light_grid::find_voxel(tree, corner.data(), voxel))
					{
						continue;
					}

					is_sunlit |= is_sun_env(com_world, voxel.light_index);
					if (!voxel.light_index)
					{
						unlit_corners.emplace_back(corner);
					}
				}

				if (is_sunlit)
				{
					blocked_cells.insert(unlit_corners.begin(), unlit_corners.end());
				}
			}

			return blocked_cells;
		}

		light_grid::tree_data rebuild_tree(const light_grid::tree_view& tree, const std::set<cell_position>& blocked_cells, const unsigned short blocked_env)
		{
			std::vector<light_grid::grid_sample> samples;
			for (auto z = tree.coord_min_grid_space[2]; z <= tree.coord_max_grid_space[2]; z++)
			{
				for (auto y = tree.coord_min_grid_space[1]; y <= tree.coord_max_grid_space[1]; y++)
				{
					for (auto x = tree.coord_min_grid_space[0]; x <= tree.coord_max_grid_space[0]; x++)
					{
						const cell_position position{static_cast<unsigned short>(x), static_cast<unsigned short>(y), static_cast<unsigned short>(z)};
						light_grid::grid_sample sample{{position[0], position[1], position[2]}};
						if (!light_grid::find_voxel(tree, sample.grid_pos, sample.value))
						{
							continue;
						}

						if (blocked_cells.contains(position))
						{
							sample.value.light_index = blocked_env;
						}

						samples.emplace_back(sample);
					}
				}
			}

			return light_grid::build_tree(samples, 7);
		}

		std::optional<light_grid::tree_data> convert_tree(const GfxLightGridTree& source)
		{
			light_grid::tree_data tree{};
			tree.max_depth = source.maxDepth;
			tree.leaf_count = source.leafCount;
			std::copy_n(source.coordMinGridSpace, 3, tree.coord_min_grid_space);
			std::copy_n(source.coordMaxGridSpace, 3, tree.coord_max_grid_space);
			std::copy_n(source.coordHalfSizeGridSpace, 3, tree.coord_half_size_grid_space);
			tree.default_color_index_bit_count = source.defaultColorIndexBitCount;
			tree.default_light_index_bit_count = source.defaultLightIndexBitCount;
			if (!light_grid::convert_leaf_table(light_grid::make_tree_view(source, 6), 7, tree.node_table, tree.leaf_table))
			{
				return {};
			}

			return tree;
		}

		std::optional<light_grid::tree_data> convert_tree(const GfxWorld* asset)
		{
			const auto& source = asset->lightGrid.tree;
			const auto* com_world = db_find_x_asset_header_safe(ASSET_TYPE_COMWORLD, asset->name).comWorld;
			const auto* map_ents = db_find_x_asset_header_safe(ASSET_TYPE_MAP_ENTS, asset->name).mapEnts;
			if (source.nodeCount && com_world && map_ents)
			{
				if (const auto blocked_env = find_blocked_sun_env(com_world))
				{
					const auto view = light_grid::make_tree_view(source, 6);
					const auto blocked_cells = find_blocked_cells(view, com_world, map_ents);
					if (!blocked_cells.empty())
					{
						ZONETOOL_INFO("gfxworld \"%s\": %zu unlit light grid cells block the sun", asset->name, blocked_cells.size());
						return rebuild_tree(view, blocked_cells, *blocked_env);
					}
				}
			}

			return convert_tree(source);
		}
	}

	void convert_light_grid_tree(const GfxWorld* asset, zonetool::h1::GfxLightGridTree& tree, utils::memory::allocator& allocator)
	{
		const auto converted = convert_tree(asset);
		if (!converted)
		{
			if (asset->lightGrid.tree.nodeCount)
			{
				ZONETOOL_ERROR("gfxworld \"%s\": the light grid tree could not be converted", asset->name);
			}

			return;
		}

		tree.maxDepth = converted->max_depth;
		tree.nodeCount = static_cast<int>(converted->node_table.size());
		tree.leafCount = converted->leaf_count;
		std::copy_n(converted->coord_min_grid_space, 3, tree.coordMinGridSpace);
		std::copy_n(converted->coord_max_grid_space, 3, tree.coordMaxGridSpace);
		std::copy_n(converted->coord_half_size_grid_space, 3, tree.coordHalfSizeGridSpace);
		tree.defaultColorIndexBitCount = converted->default_color_index_bit_count;
		tree.defaultLightIndexBitCount = converted->default_light_index_bit_count;
		tree.p_nodeTable = allocator.allocate_array<unsigned int>(converted->node_table.size());
		std::memcpy(tree.p_nodeTable, converted->node_table.data(), converted->node_table.size() * sizeof(unsigned int));
		tree.leafTableSize = static_cast<int>(converted->leaf_table.size());
		tree.p_leafTable = allocator.allocate_array<unsigned char>(converted->leaf_table.size());
		std::memcpy(tree.p_leafTable, converted->leaf_table.data(), converted->leaf_table.size());
	}
}
