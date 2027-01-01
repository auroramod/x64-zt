#include <std_include.hpp>
#include "../include.hpp"

#include "clipmap_collision.hpp"
#include "xmodel.hpp"

namespace zonetool::iw5
{
	namespace converter::iw7
	{
		namespace collision
		{
			namespace
			{
				namespace shared = zonetool::iw7::clip_collision;

				shared::bounds to_bounds(const Bounds& bounds)
				{
					shared::bounds result{};
					std::memcpy(result.mid_point, bounds.midPoint, sizeof(result.mid_point));
					std::memcpy(result.half_size, bounds.halfSize, sizeof(result.half_size));
					return result;
				}
			}

			zonetool::iw7::clip_collision::source make_source(clipMap_t* clipmap)
			{
				shared::source result{};
				if (!clipmap)
				{
					return result;
				}

				result.name = clipmap->name ? clipmap->name.get() : "";
				result.static_model_count = clipmap->numStaticModels;
				result.trigger_model_count = clipmap->mapEnts ? clipmap->mapEnts->trigger.count : 0u;

				for (auto i = 0u; clipmap->info.materials && i < clipmap->info.numMaterials; i++)
				{
					const auto& material = clipmap->info.materials[i];
					result.materials.push_back({material.name ? material.name.get() : "?", material.surfaceFlags, material.contents,
						static_cast<std::uint32_t>(xmodel::convert_surface_flags(material.surfaceFlags))});
				}

				for (auto b = 0; clipmap->info.brushes && clipmap->info.brushBounds && b < clipmap->info.numBrushes; b++)
				{
					const auto& brush = clipmap->info.brushes[b];

					shared::source_brush out{};
					out.bounds = to_bounds(clipmap->info.brushBounds[b]);
					out.contents = clipmap->info.brushContents ? clipmap->info.brushContents[b] : 0;
					out.glass_piece_index = brush.glassPieceIndex;
					std::memcpy(out.axial_material, brush.axialMaterialNum, sizeof(out.axial_material));

					for (auto i = 0; i < brush.numsides; i++)
					{
						const auto& side = brush.sides[i];
						if (!side.plane)
						{
							continue;
						}

						shared::source_brush_side out_side{};
						std::memcpy(out_side.plane.normal, side.plane->normal, sizeof(out_side.plane.normal));
						out_side.plane.dist = side.plane->dist;
						out_side.material = side.materialNum;
						out.sides.push_back(out_side);
					}

					result.brushes.emplace_back(std::move(out));
				}

				for (auto i = 0u; clipmap->info.leafbrushNodes && i < clipmap->info.leafbrushNodesCount; i++)
				{
					const auto& node = clipmap->info.leafbrushNodes[i];

					shared::source_leafbrush_node out{};
					out.leaf_brush_count = node.leafBrushCount;
					if (node.leafBrushCount > 0)
					{
						out.brushes = node.data.leaf.brushes.get();
					}
					else
					{
						out.child_offset[0] = node.data.children.childOffset[0];
						out.child_offset[1] = node.data.children.childOffset[1];
					}
					result.leafbrush_nodes.push_back(out);
				}

				for (auto i = 0; clipmap->aabbTrees && i < clipmap->aabbTreeCount; i++)
				{
					const auto& tree = clipmap->aabbTrees[i];
					result.aabb_trees.push_back({tree.materialIndex, tree.childCount, tree.u.firstChildIndex});
				}

				if (clipmap->partitions && clipmap->triIndices && clipmap->verts && clipmap->triCount > 0 && clipmap->vertCount > 0)
				{
					for (auto i = 0; i < clipmap->partitionCount; i++)
					{
						const auto& partition = clipmap->partitions[i];
						result.partitions.push_back({partition.triCount, partition.firstTri, partition.firstVertSegment});
					}

					result.tri_indices.assign(clipmap->triIndices.get(), clipmap->triIndices.get() + clipmap->triCount * 3);
					for (auto i = 0u; i < clipmap->vertCount; i++)
					{
						result.verts.push_back({clipmap->verts[i][0], clipmap->verts[i][1], clipmap->verts[i][2]});
					}
				}

				for (auto i = 0u; clipmap->cmodels && i < clipmap->numSubModels; i++)
				{
					const auto& cmodel = clipmap->cmodels[i];

					shared::source_cmodel out{};
					out.bounds = to_bounds(cmodel.bounds);
					out.leaf_bounds = to_bounds(cmodel.leaf.bounds);
					out.radius = cmodel.radius;
					out.leaf_brush_node = cmodel.leaf.leafBrushNode;
					out.first_coll_aabb = cmodel.leaf.firstCollAabbIndex;
					out.coll_aabb_count = cmodel.leaf.collAabbCount;
					out.brush_contents = cmodel.leaf.brushContents;
					result.cmodels.push_back(out);
				}

				return result;
			}

			unsigned int iw7_material_crc(const int surface_flags)
			{
				return shared::material_crc(static_cast<std::uint32_t>(xmodel::convert_surface_flags(surface_flags)));
			}

			std::vector<havok_triangle> extract(clipMap_t* clipmap, const float scale_override)
			{
				return shared::extract(make_source(clipmap), scale_override);
			}

			world_collision extract_world(clipMap_t* clipmap)
			{
				return shared::extract_world(make_source(clipmap));
			}

			std::vector<brush_model> extract_brush_models(clipMap_t* clipmap)
			{
				return shared::extract_brush_models(make_source(clipmap));
			}

			std::vector<convex_hull> extract_phys_collmap(const PhysCollmap* collmap)
			{
				std::vector<convex_hull> out;
				if (!collmap || !collmap->geoms || !collmap->count)
				{
					return out;
				}

				for (auto g = 0u; g < collmap->count; g++)
				{
					const auto* geom = &collmap->geoms[g];

					convex_hull hull{};

					if (geom->brushWrapper)
					{
						const auto& bounds = geom->brushWrapper->bounds;

						std::vector<shared::plane> planes;
						shared::add_box_planes(planes, bounds.midPoint, bounds.halfSize);

						const auto& brush = geom->brushWrapper->brush;
						for (auto i = 0; i < brush.numsides; i++)
						{
							if (!brush.sides || !brush.sides[i].plane)
							{
								continue;
							}
							shared::plane pl{};
							std::memcpy(pl.normal, brush.sides[i].plane->normal, sizeof(float[3]));
							pl.dist = brush.sides[i].plane->dist;
							shared::add_plane(planes, pl);
						}

						if (!shared::build_convex_hull(planes, hull) || hull.verts.empty())
						{
							continue;
						}

						out.emplace_back(std::move(hull));
						continue;
					}

					const auto& half = geom->bounds.halfSize;

					std::vector<shared::plane> planes;
					const auto add_local = [&planes](const float x, const float y, const float z,
						const float dist)
					{
						shared::plane pl{};
						pl.normal[0] = x;
						pl.normal[1] = y;
						pl.normal[2] = z;
						pl.dist = dist;
						shared::add_plane(planes, pl);
					};

					auto axis = -1;
					if (geom->type == PHYS_GEOM_CYLINDER || geom->type == PHYS_GEOM_CAPSULE)
					{
						const auto same = [](const float a, const float b)
						{
							return std::fabs(a - b) <= 0.05f * std::max(1.0f, std::max(a, b));
						};
						if (same(half[1], half[2])) axis = 0;
						else if (same(half[0], half[2])) axis = 1;
						else if (same(half[0], half[1])) axis = 2;
					}

					if (axis < 0)
					{
						for (auto a = 0; a < 3; a++)
						{
							float n[3] = {};
							n[a] = 1.0f;
							add_local(n[0], n[1], n[2], half[a]);
							add_local(-n[0], -n[1], -n[2], half[a]);
						}
					}
					else
					{
						const auto u = (axis + 1) % 3;
						const auto v = (axis + 2) % 3;
						const auto radius = 0.5f * (half[u] + half[v]);
						const auto half_height = half[axis];

						constexpr auto sides = 16;
						constexpr auto two_pi = 6.28318530717958f;

						for (auto i = 0; i < sides; i++)
						{
							const auto a = two_pi * static_cast<float>(i) / sides;
							float n[3] = {};
							n[u] = std::cos(a);
							n[v] = std::sin(a);
							add_local(n[0], n[1], n[2], radius);
						}

						for (auto end = -1; end <= 1; end += 2)
						{
							float n[3] = {};
							n[axis] = static_cast<float>(end);
							add_local(n[0], n[1], n[2], half_height);

							if (geom->type != PHYS_GEOM_CAPSULE)
							{
								continue;
							}

							constexpr auto diag = 0.70710678f;
							const auto sphere = std::max(0.0f, half_height - radius);
							for (auto i = 0; i < sides; i++)
							{
								const auto a = two_pi * (static_cast<float>(i) + 0.5f) / sides;
								float c[3] = {};
								c[u] = std::cos(a) * diag;
								c[v] = std::sin(a) * diag;
								c[axis] = static_cast<float>(end) * diag;
								add_local(c[0], c[1], c[2], sphere * diag + radius);
							}
						}
					}

					if (!shared::build_convex_hull(planes, hull) || hull.verts.empty())
					{
						continue;
					}

					const auto& m = geom->orientation;
					const auto& mid = geom->bounds.midPoint;
					const auto to_model = [&m](const float x, const float y, const float z,
						float(&dst)[3])
					{
						dst[0] = x * m[0][0] + y * m[1][0] + z * m[2][0];
						dst[1] = x * m[0][1] + y * m[1][1] + z * m[2][1];
						dst[2] = x * m[0][2] + y * m[1][2] + z * m[2][2];
					};

					for (auto& vert : hull.verts)
					{
						float placed[3];
						to_model(vert[0], vert[1], vert[2], placed);
						for (auto c = 0; c < 3; c++)
						{
							vert[c] = placed[c] + mid[c];
						}
					}

					for (auto& face : hull.faces)
					{
						float normal[3];
						to_model(face.plane[0], face.plane[1], face.plane[2], normal);

						const auto length = std::sqrt(normal[0] * normal[0]
							+ normal[1] * normal[1] + normal[2] * normal[2]);
						if (length < 1e-6f || face.indices.empty())
						{
							continue;
						}

						for (auto c = 0; c < 3; c++)
						{
							face.plane[c] = normal[c] / length;
						}

						const auto& anchor = hull.verts[face.indices[0]];
						face.plane[3] = face.plane[0] * anchor[0]
							+ face.plane[1] * anchor[1] + face.plane[2] * anchor[2];
					}

					out.emplace_back(std::move(hull));
				}

				return out;
			}
		}
	}
}
