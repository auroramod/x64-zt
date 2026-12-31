#include <std_include.hpp>

#include <formats/maps/navpower.hpp>

#include "../include.hpp"
#include "aipaths.hpp"
#include "navmesh.hpp"

namespace zonetool::h1::converter::s2::navmesh
{
	namespace
	{
		using point = std::array<float, 3>;
		using polygon = std::vector<point>;

		constexpr auto walk_blocking_contents = CONTENTS_SOLID | CONTENTS_PLAYERCLIP;
		constexpr auto stock_link_usage_flags = 0x73E06Fu; // every link of the stock S2 maps
		constexpr auto clip_epsilon = 0.01f;

		struct brush_plane
		{
			point normal;
			float dist;
		};

		float dot(const point& a, const point& b)
		{
			return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
		}

		point cross(const point& a, const point& b)
		{
			return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		}

		void add_polygon(const polygon& corners, std::vector<navpower::triangle>& triangles)
		{
			for (auto i = 2u; i < corners.size(); i++)
			{
				navpower::triangle triangle{};
				std::ranges::copy(corners[0], triangle.verts[0]);
				std::ranges::copy(corners[i - 1], triangle.verts[1]);
				std::ranges::copy(corners[i], triangle.verts[2]);
				triangles.push_back(triangle);
			}
		}

		polygon plane_quad(const brush_plane& plane, const point& center, const float size)
		{
			const auto up = std::abs(plane.normal[2]) > 0.9f ? point{1.0f, 0.0f, 0.0f} : point{0.0f, 0.0f, 1.0f};
			auto side = cross(up, plane.normal);
			const auto length = std::sqrt(dot(side, side));
			for (auto& value : side)
			{
				value /= length;
			}

			const auto forward = cross(plane.normal, side);
			const auto distance = plane.dist - dot(plane.normal, center);
			const auto corner = [&](const float s, const float f)
			{
				point result{};
				for (auto i = 0; i < 3; i++)
				{
					result[i] = center[i] + plane.normal[i] * distance + side[i] * s * size + forward[i] * f * size;
				}

				return result;
			};

			return {corner(-1.0f, -1.0f), corner(1.0f, -1.0f), corner(1.0f, 1.0f), corner(-1.0f, 1.0f)};
		}

		polygon clip_behind(const polygon& corners, const brush_plane& plane)
		{
			polygon result;
			for (auto i = 0u; i < corners.size(); i++)
			{
				const auto& current = corners[i];
				const auto& next = corners[(i + 1) % corners.size()];
				const auto current_distance = dot(plane.normal, current) - plane.dist;
				const auto next_distance = dot(plane.normal, next) - plane.dist;
				if (current_distance <= clip_epsilon)
				{
					result.push_back(current);
				}

				if ((current_distance <= clip_epsilon) != (next_distance <= clip_epsilon))
				{
					const auto fraction = current_distance / (current_distance - next_distance);
					point crossing{};
					for (auto axis = 0; axis < 3; axis++)
					{
						crossing[axis] = current[axis] + (next[axis] - current[axis]) * fraction;
					}

					result.push_back(crossing);
				}
			}

			return result;
		}

		std::vector<brush_plane> brush_planes(const ClipInfo& info, const cbrush_t& brush, const Bounds& bounds)
		{
			std::vector<brush_plane> planes;
			for (auto axis = 0; axis < 3; axis++)
			{
				for (const auto sign : {-1.0f, 1.0f})
				{
					brush_plane plane{};
					plane.normal[axis] = sign;
					plane.dist = sign * bounds.midPoint[axis] + bounds.halfSize[axis];
					planes.push_back(plane);
				}
			}

			for (auto i = 0u; i < brush.numsides; i++)
			{
				const auto& source = info.planes[brush.sides[i].planeIndex];
				planes.push_back({{source.normal[0], source.normal[1], source.normal[2]}, source.dist});
			}

			return planes;
		}

		void add_brush(const ClipInfo& info, const cbrush_t& brush, const Bounds& bounds, std::vector<navpower::triangle>& triangles)
		{
			const point center{bounds.midPoint[0], bounds.midPoint[1], bounds.midPoint[2]};
			const auto size = 2.0f * (bounds.halfSize[0] + bounds.halfSize[1] + bounds.halfSize[2]);
			const auto planes = brush_planes(info, brush, bounds);
			for (auto i = 0u; i < planes.size(); i++)
			{
				auto face = plane_quad(planes[i], center, size);
				for (auto j = 0u; j < planes.size() && !face.empty(); j++)
				{
					if (i != j)
					{
						face = clip_behind(face, planes[j]);
					}
				}

				add_polygon(face, triangles);
			}
		}

		void mark_leaf_brushes(const ClipInfo& info, const int root, std::vector<bool>& marked)
		{
			const auto& tree = info.bCollisionTree;
			std::vector<bool> visited(tree.leafbrushNodesCount);
			std::vector<unsigned int> open{static_cast<unsigned int>(root)};
			while (!open.empty())
			{
				const auto index = open.back();
				open.pop_back();
				if (index >= tree.leafbrushNodesCount || visited[index])
				{
					continue;
				}

				visited[index] = true;
				const auto& node = tree.leafbrushNodes[index];
				if (node.leafBrushCount > 0)
				{
					for (const auto brush : std::span(node.data.leaf.brushes, node.leafBrushCount))
					{
						marked[brush] = true;
					}

					continue;
				}

				if (node.leafBrushCount < 0)
				{
					open.push_back(index + 1);
				}

				for (const auto offset : node.data.children.childOffset)
				{
					if (offset)
					{
						open.push_back(index + offset);
					}
				}
			}
		}

		void mark_partitions(const CollisionAabbTree* trees, const unsigned int index, std::vector<bool>& marked)
		{
			const auto& tree = trees[index];
			if (!tree.childCount)
			{
				marked[tree.u.partitionIndex] = true;
				return;
			}

			for (auto i = 0u; i < tree.childCount; i++)
			{
				mark_partitions(trees, tree.u.firstChildIndex + i, marked);
			}
		}

		void add_brushes(const clipMap_t* asset, std::vector<navpower::triangle>& triangles)
		{
			const auto& info = asset->info;
			const auto& brushes = info.bCollisionData;
			std::vector<bool> moving(brushes.numBrushes);
			for (auto i = 1u; i < asset->numSubModels; i++)
			{
				mark_leaf_brushes(info, asset->cmodels[i].leaf.leafBrushNode, moving);
			}

			for (auto i = 0u; i < brushes.numBrushes; i++)
			{
				if (!moving[i] && (brushes.brushContents[i] & walk_blocking_contents))
				{
					add_brush(info, brushes.brushes[i], brushes.brushBounds[i], triangles);
				}
			}
		}

		void add_patches(const clipMap_t* asset, std::vector<navpower::triangle>& triangles)
		{
			const auto& info = asset->info;
			const auto& trees = info.pCollisionTree;
			const auto& data = info.pCollisionData;
			std::vector<bool> moving(data.partitionCount);
			for (auto i = 1u; i < asset->numSubModels; i++)
			{
				const auto& leaf = asset->cmodels[i].leaf;
				for (auto j = 0u; j < leaf.collAabbCount; j++)
				{
					mark_partitions(trees.aabbTrees, leaf.firstCollAabbIndex + j, moving);
				}
			}

			std::vector<bool> walkable(data.partitionCount);
			for (const auto& tree : std::span(trees.aabbTrees, trees.aabbTreeCount))
			{
				if (!tree.childCount && !moving[tree.u.partitionIndex] && (info.materials[tree.materialIndex].contents & walk_blocking_contents))
				{
					walkable[tree.u.partitionIndex] = true;
				}
			}

			for (auto i = 0; i < data.partitionCount; i++)
			{
				if (!walkable[i])
				{
					continue;
				}

				const auto& partition = data.partitions[i];
				const auto* verts = data.verts + 1024u * partition.firstVertSegment;
				for (auto j = partition.firstTri; j < partition.firstTri + partition.triCount; j++)
				{
					const auto* indices = &data.triIndices[3 * j];
					navpower::triangle triangle{};
					std::memcpy(triangle.verts[0], verts[indices[0]], sizeof(triangle.verts[0]));
					std::memcpy(triangle.verts[1], verts[indices[2]], sizeof(triangle.verts[1]));
					std::memcpy(triangle.verts[2], verts[indices[1]], sizeof(triangle.verts[2]));

					triangles.push_back(triangle);
				}
			}
		}

		std::vector<navpower::triangle> model_triangles(const XModel* model)
		{
			std::vector<navpower::triangle> triangles;
			if (!model->collSurfs || model->collLod < 0 || model->collLod >= model->numLods)
			{
				return triangles;
			}

			const auto* surfaces = model->lodInfo[model->collLod].modelSurfs;
			if (!surfaces || !surfaces->surfs)
			{
				return triangles;
			}

			auto coll_surf = 0u;
			for (const auto& surface : std::span(surfaces->surfs, surfaces->numsurfs))
			{
				for (const auto& list : std::span(surface.rigidVertLists, surface.rigidVertListCount))
				{
					if (coll_surf >= model->numCollSurfs)
					{
						return triangles;
					}

					if (!(model->collSurfs[coll_surf++].contents & walk_blocking_contents))
					{
						continue;
					}

					for (const auto& face : std::span(surface.triIndices + list.triOffset, list.triCount))
					{
						navpower::triangle triangle{};
						std::memcpy(triangle.verts[0], surface.verts0.packedVerts0[face.v1].xyz, sizeof(triangle.verts[0]));
						std::memcpy(triangle.verts[1], surface.verts0.packedVerts0[face.v3].xyz, sizeof(triangle.verts[1]));
						std::memcpy(triangle.verts[2], surface.verts0.packedVerts0[face.v2].xyz, sizeof(triangle.verts[2]));
						triangles.push_back(triangle);
					}
				}
			}

			return triangles;
		}

		void add_static_models(const ClipInfo& info, std::vector<navpower::triangle>& triangles)
		{
			std::unordered_map<const XModel*, std::vector<navpower::triangle>> models;
			const auto& data = info.sCollisionData;
			for (const auto& instance : std::span(data.staticModelList, data.numStaticModels))
			{
				if (!instance.xmodel)
				{
					continue;
				}

				const auto [model, added] = models.try_emplace(instance.xmodel);
				if (added)
				{
					model->second = model_triangles(instance.xmodel);
				}

				const auto& inverse = instance.invScaledAxis;
				float length_squared[3]{};
				for (auto axis = 0; axis < 3; axis++)
				{
					length_squared[axis] = inverse[0][axis] * inverse[0][axis] + inverse[1][axis] * inverse[1][axis] + inverse[2][axis] * inverse[2][axis];
				}

				for (const auto& source : model->second)
				{
					navpower::triangle triangle{};
					for (auto corner = 0; corner < 3; corner++)
					{
						for (auto i = 0; i < 3; i++)
						{
							triangle.verts[corner][i] = instance.origin[i];
							for (auto axis = 0; axis < 3; axis++)
							{
								triangle.verts[corner][i] += source.verts[corner][axis] * inverse[i][axis] / length_squared[axis];
							}
						}
					}

					triangles.push_back(triangle);
				}
			}
		}

		std::vector<point> walkable_points(const clipMap_t* asset, const std::span<const pathnode_t> nodes)
		{
			std::vector<point> points;
			for (const auto& node : nodes)
			{
				const auto& origin = node.constant.vLocalOrigin;
				points.push_back({origin[0], origin[1], origin[2]});
			}

			if (asset->mapEnts)
			{
				const auto& spawns = asset->mapEnts->spawnList;
				for (const auto& spawn : std::span(spawns.spawns, spawns.spawnsCount))
				{
					points.push_back({spawn.origin[0], spawn.origin[1], spawn.origin[2]});
				}
			}

			return points;
		}

		zonetool::s2::nav_link_point_s link_point(const pathnode_t& node)
		{
			zonetool::s2::nav_link_point_s result{};
			std::memcpy(result.m_Pt1, node.constant.vLocalOrigin, sizeof(result.m_Pt1));
			std::memcpy(result.m_Pt2, node.constant.vLocalOrigin, sizeof(result.m_Pt2));
			return result;
		}

		std::vector<zonetool::s2::nav_link_creation_data_s> traversal_links(const std::span<const pathnode_t> nodes)
		{
			std::vector<zonetool::s2::nav_link_creation_data_s> links;
			for (const auto& begin : nodes)
			{
				if (begin.constant.type != NODE_NEGOTIATION_BEGIN || !begin.constant.target || !begin.constant.animscript)
				{
					continue;
				}

				const auto end = std::ranges::find_if(nodes, [&](const pathnode_t& node)
				{
					return node.constant.type == NODE_NEGOTIATION_END && node.constant.targetname == begin.constant.target;
				});
				if (end == nodes.end())
				{
					continue;
				}

				zonetool::s2::nav_link_creation_data_s link{};
				link.m_Start = link_point(begin);
				link.m_End = link_point(*end);
				link.m_Animscript = aipaths::convert_traversal(begin.constant.animscript);
				link.m_Target = static_cast<zonetool::s2::scr_string_t>(begin.constant.target);
				link.m_UsageFlags = stock_link_usage_flags;
				link.m_PenaltyMult = 1.0f;
				links.push_back(link);
			}

			return links;
		}
	}

	void dump(const clipMap_t* asset)
	{
		const auto* paths = zonetool::h1::db_find_x_asset_header_safe(ASSET_TYPE_PATHDATA, asset->name).pathData;
		const auto nodes = paths && paths->nodes ? std::span<const pathnode_t>(paths->nodes, paths->nodeCount) : std::span<const pathnode_t>{};

		std::vector<navpower::triangle> triangles;
		add_brushes(asset, triangles);
		add_patches(asset, triangles);
		add_static_models(asset->info, triangles);

		auto graph = navpower::build_graph(triangles, walkable_points(asset, nodes)).graph;
		if (graph.empty())
		{
			ZONETOOL_WARNING("navmesh \"%s\": nothing generated, zombie modes crash without it", asset->name);
			return;
		}

		zonetool::s2::nav_resource_s resource{};
		resource.modelIdx = -1;
		resource.graphSize = static_cast<int>(graph.size());
		resource.pGraphBuffer = reinterpret_cast<char*>(graph.data());

		auto links = traversal_links(nodes);
		zonetool::s2::NavMeshData navmesh{};
		navmesh.name = asset->name;
		navmesh.version = 15;
		navmesh.hasExposureData = 1;
		navmesh.numNavResources = 1;
		navmesh.navResources = &resource;
		navmesh.numLinkCreationData = static_cast<int>(links.size());
		navmesh.linkCreationData = links.empty() ? nullptr : links.data();

		zonetool::s2::nav_mesh::dump(&navmesh);
		add_csv_row(zonetool::s2::type_to_string(zonetool::s2::ASSET_TYPE_NAVMESH), asset->name);
		ZONETOOL_INFO("navmesh \"%s\": %zu collision triangles, %zu path nodes, %zu traversal links", asset->name, triangles.size(), nodes.size(), links.size());
	}
}
