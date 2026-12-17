#include <std_include.hpp>

#include "../include.hpp"
#include "clipmap.hpp"
#include "fxworld.hpp"
#include "sound.hpp"
#include "xanim.hpp"
#include "xmodel.hpp"

#include <h1/assets/clipmap.hpp>
#include <h1/assets/mapents.hpp>
#include <h1/assets/physworld.hpp>

#include <iw7/common/havok.hpp>

#include <xsk/gsc/engine/iw7.hpp>
#include <xsk/gsc/engine/h1.hpp>

namespace zonetool::iw7::converter::h1::clipmap
{
	namespace
	{
		namespace target = zonetool::h1;

		clipMap_t* pending_clipmap = nullptr;
		MapEnts* pending_map_ents = nullptr;
		std::set<std::string> animations;

		vec3 operator-(const vec3& a, const vec3& b)
		{
			return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
		}

		vec3 cross(const vec3& a, const vec3& b)
		{
			return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		}

		float dot(const vec3& a, const vec3& b)
		{
			return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
		}

		float length(const vec3& a)
		{
			return std::sqrt(dot(a, a));
		}

		struct box
		{
			vec3 min{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
			vec3 max{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

			void include(const vec3& point)
			{
				for (auto axis = 0; axis < 3; axis++)
				{
					this->min[axis] = std::min(this->min[axis], point[axis]);
					this->max[axis] = std::max(this->max[axis], point[axis]);
				}
			}

			void include(const box& other)
			{
				this->include(other.min);
				this->include(other.max);
			}

			bool empty() const
			{
				return this->min[0] > this->max[0];
			}
		};

		std::vector<std::array<std::size_t, 3>> triangulate_hull(const std::vector<vec3>& points)
		{
			constexpr auto epsilon = 0.05f;
			struct face_plane
			{
				vec3 normal;
				float dist;
			};

			std::vector<face_plane> planes;
			const auto count = points.size();
			for (auto i = 0u; i < count; i++)
			{
				for (auto j = i + 1; j < count; j++)
				{
					for (auto k = j + 1; k < count; k++)
					{
						auto normal = cross(points[j] - points[i], points[k] - points[i]);
						const auto normal_length = length(normal);
						if (normal_length < 1e-4f)
						{
							continue;
						}

						for (auto& value : normal)
						{
							value /= normal_length;
						}

						auto dist = dot(normal, points[i]);
						auto above = false;
						auto below = false;
						for (const auto& point : points)
						{
							const auto side = dot(normal, point) - dist;
							above |= side > epsilon;
							below |= side < -epsilon;
							if (above && below)
							{
								break;
							}
						}

						if (above && below)
						{
							continue;
						}

						if (above)
						{
							normal = {-normal[0], -normal[1], -normal[2]};
							dist = -dist;
						}

						const auto known = std::ranges::any_of(planes, [&](const face_plane& plane)
						{
							return dot(plane.normal, normal) > 0.9999f && std::abs(plane.dist - dist) < epsilon;
						});
						if (!known)
						{
							planes.push_back({normal, dist});
						}
					}
				}
			}

			std::vector<std::array<std::size_t, 3>> triangles;
			for (const auto& plane : planes)
			{
				std::vector<std::size_t> face;
				for (auto i = 0u; i < count; i++)
				{
					if (std::abs(dot(plane.normal, points[i]) - plane.dist) > epsilon)
					{
						continue;
					}

					const auto duplicate = std::ranges::any_of(face, [&](const std::size_t other)
					{
						return length(points[other] - points[i]) < epsilon;
					});
					if (!duplicate)
					{
						face.push_back(i);
					}
				}

				if (face.size() < 3)
				{
					continue;
				}

				vec3 center{};
				for (const auto index : face)
				{
					for (auto axis = 0; axis < 3; axis++)
					{
						center[axis] += points[index][axis] / static_cast<float>(face.size());
					}
				}

				auto tangent = points[face[0]] - center;
				const auto tangent_length = length(tangent);
				for (auto& value : tangent)
				{
					value /= tangent_length;
				}

				const auto bitangent = cross(plane.normal, tangent);
				std::ranges::sort(face, [&](const std::size_t a, const std::size_t b)
				{
					const auto da = points[a] - center;
					const auto db = points[b] - center;
					return std::atan2(dot(da, bitangent), dot(da, tangent)) < std::atan2(dot(db, bitangent), dot(db, tangent));
				});

				for (auto i = 1u; i + 1 < face.size(); i++)
				{
					triangles.push_back({face[0], face[i], face[i + 1]});
				}
			}

			return triangles;
		}

		class collision_builder
		{
		public:
			std::vector<collision_material> materials;

			std::uint16_t get_material(const HavokPhysicsShapeTagData* tag)
			{
				const collision_material material
				{
					.contents = tag ? static_cast<int>(tag->collisionFilterInfo) : static_cast<int>(target::CONTENTS_SOLID),
					.surface_flags = tag ? static_cast<int>(convert_surface_flags(static_cast<std::uint32_t>(tag->userData))) : 0,
				};

				const auto [itr, inserted] = this->material_lookup.try_emplace(material, static_cast<std::uint16_t>(this->materials.size()));
				if (inserted)
				{
					this->materials.push_back(material);
				}

				return itr->second;
			}

			void add_hull(std::vector<collision_triangle>& triangles, const std::vector<vec3>& points, const std::uint16_t material)
			{
				for (const auto& [a, b, c] : triangulate_hull(points))
				{
					triangles.push_back({{points[a], points[b], points[c]}, material});
				}
			}

		private:
			std::map<collision_material, std::uint16_t> material_lookup;
		};

		const HavokPhysicsShapeTagData* find_tag(const HavokPhysicsShapeList* list, const std::uint16_t tag)
		{
			return tag < static_cast<std::uint32_t>(list->shapeTagData.size) ? &list->shapeTagData.data[tag] : nullptr;
		}

		vec3 scale_point(const vec3& point, const float scale)
		{
			return {point[0] * scale, point[1] * scale, point[2] * scale};
		}

		vec3 read_shared_vertex(const hknpCompressedMeshShapeTree& tree, const std::uint32_t index)
		{
			const auto& min = tree.domain.min;
			const auto& max = tree.domain.max;
			const auto word = tree.sharedVertices.data[index];
			return vec3{
				min.x + static_cast<float>(word & 0x1FFFFF) * (max.x - min.x) / static_cast<float>((1u << 21) - 1),
				min.y + static_cast<float>(word >> 21 & 0x1FFFFF) * (max.y - min.y) / static_cast<float>((1u << 21) - 1),
				min.z + static_cast<float>(word >> 42) * (max.z - min.z) / static_cast<float>((1u << 22) - 1)};
		}

		vec3 read_section_vertex(const hknpCompressedMeshShapeTree& tree, const hkcdStaticMeshTreeBaseSection& section, const std::uint8_t index)
		{
			if (index < section.numPackedVertices)
			{
				const auto word = tree.packedVertices.data[section.firstPackedVertex + index];
				return vec3{
					section.codecParms[0] + static_cast<float>(word & 0x7FF) * section.codecParms[3],
					section.codecParms[1] + static_cast<float>(word >> 11 & 0x7FF) * section.codecParms[4],
					section.codecParms[2] + static_cast<float>(word >> 22) * section.codecParms[5]};
			}

			const auto slot = (section.sharedVertices >> 8) + index - section.numPackedVertices;
			return read_shared_vertex(tree, static_cast<std::uint32_t>(section.page) << 16 | tree.sharedVerticesIndex.data[slot]);
		}

		std::optional<std::vector<vec3>> read_convex_points(const hknpCompressedMeshShapeTree& tree, const hkcdStaticMeshTreeBaseSection& section,
			const std::uint8_t index)
		{
			const auto slot = (section.sharedVertices >> 8) + index - section.numPackedVertices;
			const auto header = tree.sharedVerticesIndex.data[slot];
			const auto count = static_cast<std::uint32_t>(header >> 8);
			if (index < section.numPackedVertices || (header & 0xCF) != HKNP_CUSTOM_PRIMITIVE_CONVEX || (header & 0x30) != 0 || count < 4)
			{
				return {};
			}

			const auto first = static_cast<std::uint32_t>(section.page) << 16 | tree.sharedVerticesIndex.data[slot + 1];
			std::vector<vec3> points;
			for (auto i = 0u; i < count; i++)
			{
				points.push_back(read_shared_vertex(tree, first + i));
			}

			return points;
		}

		std::vector<collision_triangle> read_compressed_mesh(collision_builder& builder, const HavokPhysicsShapeList* list,
			const hknpCompressedMeshShape* shape, const float scale)
		{
			std::vector<collision_triangle> triangles;
			const auto& tree = shape->data->meshTree;
			auto unsupported = 0u;
			for (auto s = 0; s < tree.sections.size; s++)
			{
				const auto& section = tree.sections.data[s];
				const auto first_primitive = section.primitives >> 8;
				const auto primitive_count = section.primitives & 0xFF;
				std::vector<std::uint16_t> tags(primitive_count, 0xFFFF);
				for (auto r = 0u; r < (section.dataRuns & 0xFF); r++)
				{
					const auto& run = tree.primitiveDataRuns.data[(section.dataRuns >> 8) + r];
					for (auto k = run.index; k < run.index + run.count && k < primitive_count; k++)
					{
						tags[k] = run.value;
					}
				}

				for (auto p = 0u; p < primitive_count; p++)
				{
					const auto& indices = tree.primitives.data[first_primitive + p].indices;
					const auto material = builder.get_material(find_tag(list, tags[p]));
					if (indices[1] == indices[2] && indices[2] == indices[3])
					{
						if (auto points = read_convex_points(tree, section, indices[0]))
						{
							for (auto& point : *points)
							{
								point = scale_point(point, scale);
							}

							builder.add_hull(triangles, *points, material);
						}
						else
						{
							unsupported++;
						}

						continue;
					}

					const auto a = scale_point(read_section_vertex(tree, section, indices[0]), scale);
					const auto b = scale_point(read_section_vertex(tree, section, indices[1]), scale);
					const auto c = scale_point(read_section_vertex(tree, section, indices[2]), scale);
					triangles.push_back({{a, b, c}, material});
					if (indices[2] != indices[3])
					{
						triangles.push_back({{a, c, scale_point(read_section_vertex(tree, section, indices[3]), scale)}, material});
					}
				}
			}

			if (unsupported)
			{
				ZONETOOL_WARNING("clipmap: %u convex primitives have an unsupported vertex format", unsupported);
			}

			return triangles;
		}

		std::vector<collision_triangle> read_compound_shape(collision_builder& builder, const havok::binary::packfile_reader& reader,
			const HavokPhysicsShapeList* list, const hknpDynamicCompoundShape* shape)
		{
			std::vector<collision_triangle> triangles;
			for (auto i = 0; i < shape->instances.size; i++)
			{
				const auto& instance = shape->instances.data[i];
				if (!instance.shape || reader.class_name(instance.shape) != "hknpConvexPolytopeShape")
				{
					continue;
				}

				const auto* polytope = static_cast<const hknpConvexPolytopeShape*>(instance.shape);
				std::vector<vec3> points;
				for (auto v = 0u; v < polytope->vertices.size; v++)
				{
					const auto& vertex = polytope->vertices.data()[v];
					vec3 point{};
					for (auto axis = 0; axis < 3; axis++)
					{
						point[axis] = (&instance.rotation[0].x)[axis] * vertex.x * instance.scale.x
							+ (&instance.rotation[1].x)[axis] * vertex.y * instance.scale.y
							+ (&instance.rotation[2].x)[axis] * vertex.z * instance.scale.z
							+ (&instance.translation.x)[axis];
					}

					points.push_back(scale_point(point, 32.0f));
				}

				builder.add_hull(triangles, points, builder.get_material(find_tag(list, instance.shapeTag)));
			}

			return triangles;
		}

		struct collision_output
		{
			std::vector<target::CollisionAabbTree> aabb_trees;
			std::vector<target::CollisionPartition> partitions;
			std::vector<vec3> verts;
			std::vector<std::uint16_t> tri_indices;
			std::vector<std::array<vec3, 3>> tri_verts;
			std::map<vec3, std::uint32_t> vert_lookup;
		};

		box triangle_bounds(const collision_triangle& triangle)
		{
			box bounds;
			for (const auto& vert : triangle.verts)
			{
				bounds.include(vert);
			}

			return bounds;
		}

		void set_node_bounds(target::CollisionAabbTree& node, const box& bounds)
		{
			for (auto axis = 0; axis < 3; axis++)
			{
				node.midPoint[axis] = (bounds.min[axis] + bounds.max[axis]) * 0.5f;
				node.halfSize[axis] = (bounds.max[axis] - bounds.min[axis]) * 0.5f + 0.01f;
			}
		}

		std::uint32_t add_vertex(collision_output& output, const vec3& vert, const std::uint32_t base)
		{
			if (const auto itr = output.vert_lookup.find(vert); itr != output.vert_lookup.end() && itr->second >= base)
			{
				return itr->second - base;
			}

			const auto index = static_cast<std::uint32_t>(output.verts.size());
			output.verts.push_back(vert);
			output.vert_lookup[vert] = index;
			return index - base;
		}

		int add_partition(collision_output& output, const std::vector<collision_triangle>& triangles, const std::span<const std::uint32_t> items)
		{
			const auto segment = static_cast<std::uint32_t>(output.verts.size() > 60000 ? (output.verts.size() - 60000) / 1024 : 0);
			if (segment > 0xFF)
			{
				throw std::runtime_error("clipmap: collision vertices exceed the H1 vertex segment range");
			}

			target::CollisionPartition partition{};
			partition.triCount = static_cast<unsigned char>(items.size());
			partition.firstVertSegment = static_cast<unsigned char>(segment);
			partition.firstTri = static_cast<int>(output.tri_indices.size() / 3);
			for (const auto item : items)
			{
				const auto& source = triangles[item].verts;
				const std::array<vec3, 3> verts{source[0], source[2], source[1]}; // front face order (0x4CEB40)
				for (const auto& vert : verts)
				{
					output.tri_indices.push_back(static_cast<std::uint16_t>(add_vertex(output, vert, segment * 1024)));
				}

				output.tri_verts.push_back(verts);
			}

			output.partitions.push_back(partition);
			return static_cast<int>(output.partitions.size() - 1);
		}

		void build_node(collision_output& output, const std::size_t slot, const std::vector<collision_triangle>& triangles,
			const std::vector<box>& bounds, std::span<std::uint32_t> items, const std::uint16_t material)
		{
			box node_bounds;
			box centers;
			for (const auto item : items)
			{
				node_bounds.include(bounds[item]);
				centers.include(vec3{(bounds[item].min[0] + bounds[item].max[0]) * 0.5f, (bounds[item].min[1] + bounds[item].max[1]) * 0.5f,
					(bounds[item].min[2] + bounds[item].max[2]) * 0.5f});
			}

			set_node_bounds(output.aabb_trees[slot], node_bounds);
			output.aabb_trees[slot].materialIndex = material;
			if (items.size() <= 16)
			{
				output.aabb_trees[slot].childCount = 0;
				output.aabb_trees[slot].u.partitionIndex = add_partition(output, triangles, items);
				return;
			}

			auto axis = 0;
			for (auto a = 1; a < 3; a++)
			{
				if (centers.max[a] - centers.min[a] > centers.max[axis] - centers.min[axis])
				{
					axis = a;
				}
			}

			const auto middle = items.begin() + items.size() / 2;
			std::ranges::nth_element(items, middle, [&](const std::uint32_t a, const std::uint32_t b)
			{
				return bounds[a].min[axis] + bounds[a].max[axis] < bounds[b].min[axis] + bounds[b].max[axis];
			});

			const auto first_child = output.aabb_trees.size();
			output.aabb_trees.resize(first_child + 2);
			output.aabb_trees[slot].childCount = 2;
			output.aabb_trees[slot].u.firstChildIndex = static_cast<int>(first_child);
			const auto half = static_cast<std::size_t>(middle - items.begin());
			build_node(output, first_child, triangles, bounds, items.subspan(0, half), material);
			build_node(output, first_child + 1, triangles, bounds, items.subspan(half), material);
		}

		struct collision_roots
		{
			unsigned int first;
			unsigned int count;
			int contents;
			box bounds;
		};

		collision_roots add_collision(collision_output& output, const collision_builder& builder, const std::vector<collision_triangle>& triangles)
		{
			std::map<std::uint16_t, std::vector<std::uint32_t>> by_material;
			std::vector<box> bounds(triangles.size());
			collision_roots roots{static_cast<unsigned int>(output.aabb_trees.size()), 0, 0, {}};
			for (auto i = 0u; i < triangles.size(); i++)
			{
				bounds[i] = triangle_bounds(triangles[i]);
				roots.bounds.include(bounds[i]);
				by_material[triangles[i].material].push_back(i);
				roots.contents |= builder.materials[triangles[i].material].contents;
			}

			roots.count = static_cast<unsigned int>(by_material.size());
			output.aabb_trees.resize(output.aabb_trees.size() + by_material.size());
			auto slot = roots.first;
			for (auto& [material, items] : by_material)
			{
				build_node(output, slot++, triangles, bounds, items, material);
			}

			return roots;
		}

		std::uint8_t* make_walkable_edges(const collision_output& output, utils::memory::allocator& allocator)
		{
			const auto tri_count = output.tri_verts.size();
			const auto size = ((tri_count + 2 * tri_count + 31) >> 3) & 0x1FFFFFFC;
			auto* bits = allocator.allocate_array<std::uint8_t>(size);
			for (auto t = 0u; t < tri_count; t++)
			{
				const auto& verts = output.tri_verts[t];
				const auto normal = cross(verts[0] - verts[2], verts[0] - verts[1]);
				const auto normal_length = length(normal);
				if (normal_length <= 0.0f || normal[2] < 0.7f * normal_length)
				{
					continue;
				}

				for (auto e = 0u; e < 3; e++)
				{
					const auto bit = t * 3 + e;
					bits[bit >> 3] |= static_cast<std::uint8_t>(1 << (bit & 7));
				}
			}

			return bits;
		}

		std::array<std::array<float, 3>, 3> invert(const float (&m)[3][3])
		{
			const auto det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
				- m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
				+ m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
			const auto inv = det != 0.0f ? 1.0f / det : 0.0f;
			std::array<std::array<float, 3>, 3> result{};
			result[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) * inv;
			result[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * inv;
			result[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * inv;
			result[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) * inv;
			result[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * inv;
			result[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * inv;
			result[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) * inv;
			result[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * inv;
			result[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * inv;
			return result;
		}

		box static_model_bounds(const cStaticModel_s& model)
		{
			const auto axis = invert(model.invScaledAxis);
			const auto& bounds = model.xmodel->bounds;
			box result;
			for (auto corner = 0; corner < 8; corner++)
			{
				const vec3 local
				{
					bounds.midPoint[0] + ((corner & 1) ? bounds.halfSize[0] : -bounds.halfSize[0]),
					bounds.midPoint[1] + ((corner & 2) ? bounds.halfSize[1] : -bounds.halfSize[1]),
					bounds.midPoint[2] + ((corner & 4) ? bounds.halfSize[2] : -bounds.halfSize[2]),
				};

				vec3 world{model.origin[0], model.origin[1], model.origin[2]};
				for (auto row = 0; row < 3; row++)
				{
					for (auto column = 0; column < 3; column++)
					{
						world[column] += local[row] * axis[row][column];
					}
				}

				result.include(world);
			}

			return result;
		}

		template <typename B>
		void set_bounds(B& bounds, const box& source)
		{
			for (auto axis = 0; axis < 3; axis++)
			{
				bounds.midPoint[axis] = (source.min[axis] + source.max[axis]) * 0.5f;
				bounds.halfSize[axis] = (source.max[axis] - source.min[axis]) * 0.5f;
			}
		}

		void build_smodel_node(std::vector<target::SModelAabbNode>& nodes, const std::size_t slot, const std::vector<box>& bounds,
			std::span<std::uint16_t> items, const unsigned short model_count, std::vector<std::uint16_t>& order)
		{
			box node_bounds;
			for (const auto item : items)
			{
				node_bounds.include(bounds[item]);
			}

			set_bounds(nodes[slot].bounds, node_bounds);
			if (items.size() <= 4)
			{
				nodes[slot].firstChild = static_cast<unsigned short>(order.size());
				nodes[slot].childCount = static_cast<unsigned short>(items.size());
				order.insert(order.end(), items.begin(), items.end());
				return;
			}

			auto axis = 0;
			for (auto a = 1; a < 3; a++)
			{
				if (node_bounds.max[a] - node_bounds.min[a] > node_bounds.max[axis] - node_bounds.min[axis])
				{
					axis = a;
				}
			}

			const auto middle = items.begin() + items.size() / 2;
			std::ranges::nth_element(items, middle, [&](const std::uint16_t a, const std::uint16_t b)
			{
				return bounds[a].min[axis] + bounds[a].max[axis] < bounds[b].min[axis] + bounds[b].max[axis];
			});

			const auto first_child = nodes.size();
			nodes.resize(first_child + 2);
			nodes[slot].firstChild = static_cast<unsigned short>(model_count + first_child);
			nodes[slot].childCount = 2;
			const auto half = static_cast<std::size_t>(middle - items.begin());
			build_smodel_node(nodes, first_child, bounds, items.subspan(0, half), model_count, order);
			build_smodel_node(nodes, first_child + 1, bounds, items.subspan(half), model_count, order);
		}

		void convert_static_models(const clipMap_t* asset, target::ClipInfo& info, utils::memory::allocator& allocator)
		{
			std::vector<std::uint16_t> items;
			std::vector<box> bounds(asset->numStaticModels);
			auto missing_collision = 0u;
			for (auto i = 0u; i < asset->numStaticModels && i < 0xFFFF; i++)
			{
				const auto& model = asset->staticModelList[i];
				if (!model.xmodel)
				{
					continue;
				}

				if (!model.xmodel->numCollSurfs)
				{
					missing_collision++;
					continue;
				}

				bounds[i] = static_model_bounds(model);
				items.push_back(static_cast<std::uint16_t>(i));
			}

			std::vector<target::SModelAabbNode> nodes(1);
			std::vector<std::uint16_t> order;
			if (!items.empty())
			{
				build_smodel_node(nodes, 0, bounds, items, static_cast<unsigned short>(items.size()), order);
			}

			info.sCollisionData.numStaticModels = static_cast<unsigned int>(order.size());
			info.sCollisionData.staticModelList = allocator.allocate_array<target::cStaticModel_s>(order.size());
			for (auto i = 0u; i < order.size(); i++)
			{
				const auto& model = asset->staticModelList[order[i]];
				auto& new_model = info.sCollisionData.staticModelList[i];
				new_model.xmodel = reinterpret_cast<target::XModel*>(model.xmodel);
				std::memcpy(new_model.origin, model.origin, sizeof(new_model.origin));
				std::memcpy(new_model.invScaledAxis, model.invScaledAxis, sizeof(new_model.invScaledAxis));
				set_bounds(new_model.absBounds, bounds[order[i]]);
				xmodel::dump_used(model.xmodel->name);
			}

			info.sCollisionTree.numStaticModels = static_cast<unsigned short>(order.size());
			info.sCollisionTree.smodelNodeCount = static_cast<unsigned short>(nodes.size());
			info.sCollisionTree.smodelNodes = allocator.allocate_array<target::SModelAabbNode>(nodes.size());
			std::copy(nodes.begin(), nodes.end(), info.sCollisionTree.smodelNodes);
			ZONETOOL_INFO("clipmap: %zu collision static models, %zu nodes, %u without collision surfaces", order.size(), nodes.size(),
				missing_collision);
		}

		const HavokPhysicsShapeList* read_shape_list(const havok::binary::packfile_reader& reader)
		{
			if (reader.root_class_name() != "HavokPhysicsShapeList")
			{
				throw std::runtime_error(std::format("clipmap: the havok root is {}", reader.root_class_name()));
			}

			return reader.root<HavokPhysicsShapeList>();
		}

		std::vector<collision_triangle> read_world_triangles(collision_builder& builder, const clipMap_t* asset)
		{
			std::vector<collision_triangle> triangles;
			if (!asset->havokWorldShapeData || !asset->havokWorldShapeDataSize)
			{
				ZONETOOL_WARNING("clipmap \"%s\" has no havok world shape", asset->name);
				return triangles;
			}

			const havok::binary::packfile_reader reader({asset->havokWorldShapeData, asset->havokWorldShapeDataSize});
			const auto* list = read_shape_list(reader);
			for (auto i = 0; i < list->shapes.size; i++)
			{
				const auto* shape = list->shapes.data[i];
				const auto class_name = shape ? reader.class_name(shape) : std::string{};
				if (class_name != "hknpCompressedMeshShape")
				{
					ZONETOOL_WARNING("clipmap: world shape %d is \"%s\", it is not converted", i, class_name.data());
					continue;
				}

				const auto* mesh = static_cast<const hknpCompressedMeshShape*>(shape);
				if (!mesh->data)
				{
					continue;
				}

				auto shape_triangles = read_compressed_mesh(builder, list, mesh, 32.0f);
				triangles.insert(triangles.end(), shape_triangles.begin(), shape_triangles.end());
			}

			return triangles;
		}

		std::vector<std::vector<collision_triangle>> read_entity_triangles(collision_builder& builder, const MapEnts* ents)
		{
			std::vector<std::vector<collision_triangle>> models(ents ? ents->numSubModels : 0);
			if (!ents || !ents->havokEntsShapeData || !ents->havokEntsShapeDataSize)
			{
				return models;
			}

			const havok::binary::packfile_reader reader({ents->havokEntsShapeData, ents->havokEntsShapeDataSize});
			const auto* list = read_shape_list(reader);
			for (auto i = 1u; i < ents->numSubModels; i++)
			{
				const auto index = ents->cmodels[i].physicsShapeOverrideIdx;
				if (index >= static_cast<std::uint32_t>(list->shapes.size))
				{
					continue;
				}

				const auto* shape = list->shapes.data[index];
				if (shape && reader.class_name(shape) == "hknpCompressedMeshShape" && static_cast<const hknpCompressedMeshShape*>(shape)->data)
				{
					models[i] = read_compressed_mesh(builder, list, static_cast<const hknpCompressedMeshShape*>(shape), 32.0f);
					continue;
				}

				if (!shape || reader.class_name(shape) != "hknpDynamicCompoundShape")
				{
					ZONETOOL_WARNING("clipmap: brush model %u shape is \"%s\", it is not converted", i, shape ? reader.class_name(shape).data() : "");
					continue;
				}

				models[i] = read_compound_shape(builder, reader, list, static_cast<const hknpDynamicCompoundShape*>(shape));
			}

			return models;
		}

		void set_leaf(target::cLeaf_t& leaf, const collision_roots& roots)
		{
			leaf.firstCollAabbIndex = roots.first;
			leaf.collAabbCount = roots.count;
			leaf.brushContents = 0;
			leaf.terrainContents = roots.contents;
			if (!roots.bounds.empty())
			{
				set_bounds(leaf.bounds, roots.bounds);
			}
			leaf.leafBrushNode = 0;
		}

		template <typename T>
		T* copy_vector(const std::vector<T>& values, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(values.size());
			std::copy(values.begin(), values.end(), result);
			return result;
		}

		bool inside_glass_piece(const collision_triangle& tri, const std::vector<fxworld::glass_piece_bounds>& pieces)
		{
			constexpr auto margin = 4.0f;
			const vec3 centroid
			{
				(tri.verts[0][0] + tri.verts[1][0] + tri.verts[2][0]) / 3.0f,
				(tri.verts[0][1] + tri.verts[1][1] + tri.verts[2][1]) / 3.0f,
				(tri.verts[0][2] + tri.verts[1][2] + tri.verts[2][2]) / 3.0f,
			};

			for (const auto& piece : pieces)
			{
				if (std::abs(centroid[0] - piece.mid_point[0]) <= piece.half_size[0] + margin
					&& std::abs(centroid[1] - piece.mid_point[1]) <= piece.half_size[1] + margin
					&& std::abs(centroid[2] - piece.mid_point[2]) <= piece.half_size[2] + margin)
				{
					return true;
				}
			}

			return false;
		}

		target::clipMap_t* convert(clipMap_t* asset, MapEnts* ents, utils::memory::allocator& allocator)
		{
			auto* new_asset = allocator.allocate<target::clipMap_t>();
			new_asset->name = asset->name;
			new_asset->isInUse = 1;

			collision_builder builder;
			auto world_triangles = read_world_triangles(builder, asset);
			const auto& glass_pieces = fxworld::glass_pieces();
			if (!glass_pieces.empty())
			{
				std::erase_if(world_triangles, [&](const collision_triangle& tri)
				{
					return (builder.materials[tri.material].contents & target::CONTENTS_GLASS) != 0
						&& inside_glass_piece(tri, glass_pieces);
				});
			}

			std::uint16_t glass_material_index = 0;
			if (!glass_pieces.empty())
			{
				const collision_material glass_mat
				{
					.contents = static_cast<int>(target::CONTENTS_GLASS),
					.surface_flags = static_cast<int>(target::SURF_TYPE_GLASS << 20),
				};
				glass_material_index = static_cast<std::uint16_t>(builder.materials.size());
				builder.materials.push_back(glass_mat);
			}

			const auto entity_triangles = read_entity_triangles(builder, ents);

			collision_output output;
			const auto world_roots = add_collision(output, builder, world_triangles);
			std::vector<collision_roots> model_roots(entity_triangles.size());
			auto matching_models = 0u;
			auto shaped_models = 0u;
			for (auto i = 1u; i < entity_triangles.size(); i++)
			{
				model_roots[i] = add_collision(output, builder, entity_triangles[i]);
				if (entity_triangles[i].empty())
				{
					continue;
				}

				shaped_models++;
				const auto& bounds = model_roots[i].bounds;
				matching_models += std::abs((bounds.min[0] + bounds.max[0]) * 0.5f - ents->cmodels[i].bounds.midPoint[0]) < 2.0f
					&& std::abs((bounds.min[2] + bounds.max[2]) * 0.5f - ents->cmodels[i].bounds.midPoint[2]) < 2.0f;
			}

			ZONETOOL_INFO("clipmap: %u of %u brush model shapes match their cmodel bounds", matching_models, shaped_models);

			auto& info = new_asset->info;
			info.planeCount = 1;
			info.planes = allocator.allocate_array<target::cplane_s>(1);
			info.planes[0].normal[2] = 1.0f;
			info.planes[0].type = 2;

			info.numMaterials = static_cast<unsigned int>(builder.materials.size());
			info.materials = allocator.allocate_array<target::ClipMaterial>(builder.materials.size());
			for (auto i = 0u; i < builder.materials.size(); i++)
			{
				info.materials[i].name = allocator.duplicate_string(std::format("iw7_collision_{}", i));
				info.materials[i].contents = builder.materials[i].contents;
				info.materials[i].surfaceFlags = builder.materials[i].surface_flags;
			}

			if (glass_pieces.empty())
			{
				info.bCollisionTree.leafbrushNodesCount = 1;
				info.bCollisionTree.leafbrushNodes = allocator.allocate_array<target::cLeafBrushNode_s>(1);
			}
			else
			{
				constexpr unsigned char box_adjacent_sides[24]
				{
					2, 4, 3, 5,
					2, 5, 3, 4,
					0, 5, 1, 4,
					0, 4, 1, 5,
					0, 2, 1, 3,
					0, 3, 1, 2,
				};

				const auto brush_count = static_cast<unsigned int>(glass_pieces.size());
				info.bCollisionData.numBrushes = brush_count;
				info.bCollisionData.brushes = allocator.allocate_array<target::cbrush_t>(brush_count);
				info.bCollisionData.brushBounds = allocator.allocate_array<target::Bounds>(brush_count);
				info.bCollisionData.brushContents = allocator.allocate_array<int>(brush_count);
				info.bCollisionData.numBrushEdges = brush_count * 24u;
				info.bCollisionData.brushEdges = allocator.allocate_array<target::cbrushedge_t>(info.bCollisionData.numBrushEdges);

				info.bCollisionTree.numLeafBrushes = brush_count;
				info.bCollisionTree.leafbrushes = allocator.allocate_array<target::LeafBrush>(brush_count);
				info.bCollisionTree.leafbrushNodesCount = 2;
				info.bCollisionTree.leafbrushNodes = allocator.allocate_array<target::cLeafBrushNode_s>(2);
				info.bCollisionTree.leafbrushNodes[1].axis = 0;
				info.bCollisionTree.leafbrushNodes[1].leafBrushCount = static_cast<short>(brush_count);
				info.bCollisionTree.leafbrushNodes[1].contents = static_cast<int>(target::CONTENTS_GLASS);
				info.bCollisionTree.leafbrushNodes[1].data.leaf.brushes = info.bCollisionTree.leafbrushes;

				for (auto i = 0u; i < brush_count; i++)
				{
					const auto& piece = glass_pieces[i];
					auto* edges = info.bCollisionData.brushEdges + i * 24u;
					std::memcpy(edges, box_adjacent_sides, sizeof(box_adjacent_sides));

					auto& brush = info.bCollisionData.brushes[i];
					brush.numsides = 0;
					brush.glassPieceIndex = static_cast<unsigned short>(piece.piece_index + 1);
					brush.sides = nullptr;
					brush.baseAdjacentSide = edges;
					for (auto side = 0; side < 6; side++)
					{
						brush.axialMaterialNum[side & 1][side >> 1] = static_cast<short>(glass_material_index);
						brush.firstAdjacentSideOffsets[side & 1][side >> 1] = static_cast<unsigned char>(side * 4);
						brush.edgeCount[side & 1][side >> 1] = 4;
					}

					std::memcpy(info.bCollisionData.brushBounds[i].midPoint, piece.mid_point, sizeof(piece.mid_point));
					std::memcpy(info.bCollisionData.brushBounds[i].halfSize, piece.half_size, sizeof(piece.half_size));
					info.bCollisionData.brushContents[i] = static_cast<int>(target::CONTENTS_GLASS);
					info.bCollisionTree.leafbrushes[i] = static_cast<target::LeafBrush>(i);
				}

				ZONETOOL_INFO("clipmap: generated %u breakable glass brushes", brush_count);
			}

			info.pCollisionTree.aabbTreeCount = static_cast<int>(output.aabb_trees.size());
			info.pCollisionTree.aabbTrees = copy_vector(output.aabb_trees, allocator);

			info.pCollisionData.vertCount = static_cast<unsigned int>(output.verts.size());
			info.pCollisionData.verts = reinterpret_cast<target::vec3_t*>(copy_vector(output.verts, allocator));
			info.pCollisionData.triCount = static_cast<int>(output.tri_verts.size());
			info.pCollisionData.triIndices = copy_vector(output.tri_indices, allocator);
			info.pCollisionData.triEdgeIsWalkable = make_walkable_edges(output, allocator);
			info.pCollisionData.partitionCount = static_cast<int>(output.partitions.size());
			info.pCollisionData.partitions = copy_vector(output.partitions, allocator);

			convert_static_models(asset, info, allocator);
			new_asset->pInfo = &new_asset->info;

			new_asset->numNodes = 1;
			new_asset->nodes = allocator.allocate_array<target::cNode_t>(1);
			new_asset->nodes[0].plane = &info.planes[0];
			new_asset->nodes[0].children[0] = -2;
			new_asset->nodes[0].children[1] = -2;

			new_asset->numLeafs = 2;
			new_asset->leafs = allocator.allocate_array<target::cLeaf_t>(2);
			set_leaf(new_asset->leafs[1], world_roots);
			if (!glass_pieces.empty())
			{
				new_asset->leafs[1].leafBrushNode = 1;
				new_asset->leafs[1].brushContents = static_cast<int>(target::CONTENTS_GLASS);
			}

			new_asset->numSubModels = std::max(1u, ents ? ents->numSubModels : 1u);
			new_asset->cmodels = allocator.allocate_array<target::cmodel_t>(new_asset->numSubModels);
			for (auto i = 0u; i < new_asset->numSubModels; i++)
			{
				auto& cmodel = new_asset->cmodels[i];
				const auto& roots = i == 0 ? world_roots : model_roots[i];
				if (i)
				{
					set_leaf(cmodel.leaf, roots);
				}
				if (ents && i < ents->numSubModels)
				{
					std::memcpy(&cmodel.bounds, &ents->cmodels[i].bounds, sizeof(cmodel.bounds));
					cmodel.radius = ents->cmodels[i].radius;
				}
				else if (!roots.bounds.empty())
				{
					set_bounds(cmodel.bounds, roots.bounds);
					cmodel.radius = length(roots.bounds.max - roots.bounds.min) * 0.5f;
				}
			}

			new_asset->mapEnts = allocator.allocate<target::MapEnts>();
			new_asset->mapEnts->name = ents ? ents->name : asset->name;

			new_asset->stageCount = asset->stageCount;
			new_asset->stages = allocator.allocate_array<target::Stage>(asset->stageCount);
			for (auto i = 0u; i < asset->stageCount; i++)
			{
				new_asset->stages[i].name = asset->stages[i].name;
				std::memcpy(new_asset->stages[i].origin, asset->stages[i].origin, sizeof(new_asset->stages[i].origin));
				new_asset->stages[i].triggerIndex = asset->stages[i].triggerIndex;
				new_asset->stages[i].sunPrimaryLightIndex = asset->stages[i].sunPrimaryLightIndex;
				new_asset->stages[i].radiometricScale = asset->stages[i].luminanceScale;
			}

			new_asset->checksum = asset->checksum;

			box world_bounds = world_roots.bounds;
			ZONETOOL_INFO("clipmap \"%s\": %zu world triangles, %zu brush models, %zu materials, %zu aabb nodes, %zu partitions, %zu verts",
				asset->name, world_triangles.size(), entity_triangles.size(), builder.materials.size(), output.aabb_trees.size(),
				output.partitions.size(), output.verts.size());
			ZONETOOL_INFO("clipmap: world collision bounds (%g %g %g) to (%g %g %g)", world_bounds.min[0], world_bounds.min[1],
				world_bounds.min[2], world_bounds.max[0], world_bounds.max[1], world_bounds.max[2]);
			return new_asset;
		}

		xsk::gsc::iw7::context& source_tokens()
		{
			static auto context = []
			{
				auto result = std::make_unique<xsk::gsc::iw7::context>(xsk::gsc::instance::server);
				result->init(xsk::gsc::build::prod, {});
				return result;
			}();
			return *context;
		}

		xsk::gsc::h1::context& target_tokens()
		{
			static auto context = []
			{
				auto result = std::make_unique<xsk::gsc::h1::context>(xsk::gsc::instance::server);
				result->init(xsk::gsc::build::prod, {});
				return result;
			}();
			return *context;
		}

		std::string_view next_token(const std::string_view source, std::size_t& pos)
		{
			while (pos < source.size() && std::isspace(static_cast<unsigned char>(source[pos])))
			{
				pos++;
			}

			if (pos >= source.size())
			{
				return {};
			}

			const auto begin = pos;
			if (source[pos] == '"')
			{
				const auto end = source.find('"', pos + 1);
				pos = end == std::string_view::npos ? source.size() : end + 1;
				return source.substr(begin, pos - begin);
			}

			if (source[pos] == '{' || source[pos] == '}')
			{
				return source.substr(pos++, 1);
			}

			while (pos < source.size() && !std::isspace(static_cast<unsigned char>(source[pos])) && source[pos] != '"')
			{
				pos++;
			}

			return source.substr(begin, pos - begin);
		}

		std::string_view unquote(const std::string_view token)
		{
			return token.size() >= 2 && token.front() == '"' ? token.substr(1, token.size() - 2) : token;
		}

		using entity = std::vector<std::pair<std::string, std::string>>;

		std::vector<entity> read_entities(const MapEnts* asset)
		{
			std::vector<entity> entities;
			const std::string_view source(asset->entityString, std::strlen(asset->entityString));
			auto unknown_keys = 0u;
			std::size_t pos{};
			for (auto token = next_token(source, pos); !token.empty(); token = next_token(source, pos))
			{
				if (token != "{")
				{
					continue;
				}

				auto& values = entities.emplace_back();
				while (true)
				{
					auto peek = pos;
					const auto next = next_token(source, peek);
					if (next.empty() || next == "}")
					{
						pos = peek;
						break;
					}

					auto key = std::string(unquote(next_token(source, pos)));
					if (std::all_of(key.begin(), key.end(), [](const char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
					{
						const auto id = static_cast<std::uint32_t>(std::stoul(key));
						key = id ? source_tokens().token_name(id) : std::string(unquote(next_token(source, pos)));
					}

					const auto value = std::string(unquote(next_token(source, pos)));
					if (key.starts_with("_id_"))
					{
						unknown_keys++;
						continue;
					}

					values.emplace_back(std::move(key), value);
				}
			}

			if (unknown_keys)
			{
				ZONETOOL_WARNING("mapents \"%s\": %u keys have no IW7 name", asset->name, unknown_keys);
			}

			return entities;
		}

		std::string write_token_entities(const std::vector<entity>& entities)
		{
			std::string result;
			for (const auto& values : entities)
			{
				result.append("{\n");
				for (const auto& [key, value] : values)
				{
					const auto id = target_tokens().token_id(key);
					result.append(id ? std::format("{} \"{}\"\n", id, value) : std::format("0 \"{}\" \"{}\"\n", key, value));
				}
				result.append("}\n");
			}

			return result;
		}

		std::string write_named_entities(const std::vector<entity>& entities)
		{
			std::string result;
			for (const auto& values : entities)
			{
				result.append("{\n");
				for (const auto& [key, value] : values)
				{
					result.append(std::format("\"{}\" \"{}\"\n", key, value));
				}
				result.append("}\n");
			}

			return result;
		}

		void convert_triggers(const MapTriggers& source, target::MapTriggers& converted, utils::memory::allocator& allocator)
		{
			converted.count = source.count;
			converted.models = allocator.allocate_array<target::TriggerModel>(source.count);
			auto winding_models = 0u;
			for (auto i = 0u; i < source.count; i++)
			{
				converted.models[i].contents = source.models[i].contents;
				converted.models[i].hullCount = source.models[i].hullCount;
				converted.models[i].firstHull = source.models[i].firstHull;
				winding_models += source.models[i].windingCount && !source.models[i].hullCount;
			}

			converted.hullCount = source.hullCount;
			converted.hulls = allocator.allocate_array<target::TriggerHull>(source.hullCount);
			for (auto i = 0u; i < source.hullCount; i++)
			{
				std::memcpy(&converted.hulls[i].bounds, &source.hulls[i].bounds, sizeof(converted.hulls[i].bounds));
				converted.hulls[i].contents = source.hulls[i].contents;
				converted.hulls[i].slabCount = source.hulls[i].slabCount;
				converted.hulls[i].firstSlab = source.hulls[i].firstSlab;
			}

			converted.slabCount = source.slabCount;
			converted.slabs = allocator.allocate_array<target::TriggerSlab>(source.slabCount);
			for (auto i = 0u; i < source.slabCount; i++)
			{
				std::memcpy(converted.slabs[i].dir, source.slabs[i].dir, sizeof(converted.slabs[i].dir));
				converted.slabs[i].midPoint = source.slabs[i].midPoint;
				converted.slabs[i].halfSize = source.slabs[i].halfSize;
			}

			if (winding_models)
			{
				ZONETOOL_WARNING("mapents: %u trigger models use only windings, H1 has no windings", winding_models);
			}
		}

		void convert_spawns(const SpawnPointRecordList& source, target::SpawnPointRecordList& converted, utils::memory::allocator& allocator)
		{
			converted.spawnsCount = source.spawnsCount;
			converted.spawns = allocator.allocate_array<target::SpawnPointEntityRecord>(source.spawnsCount);
			for (auto i = 0u; i < source.spawnsCount; i++)
			{
				const auto& spawn = source.spawns[i];
				auto& new_spawn = converted.spawns[i];
				new_spawn.index = spawn.index;
				new_spawn.name = static_cast<target::scr_string_t>(spawn.name);
				new_spawn.target = static_cast<target::scr_string_t>(spawn.target);
				new_spawn.script_noteworthy = static_cast<target::scr_string_t>(spawn.script_noteworthy);
				new_spawn.targetname = static_cast<target::scr_string_t>(SL_GetString(""));
				std::memcpy(new_spawn.origin, spawn.origin, sizeof(new_spawn.origin));
				std::memcpy(new_spawn.angles, spawn.angles, sizeof(new_spawn.angles));
			}
		}

		target::MapEnts* convert_map_ents(const MapEnts* asset, const std::vector<entity>& entities, utils::memory::allocator& allocator)
		{
			auto* new_asset = allocator.allocate<target::MapEnts>();
			new_asset->name = asset->name;

			const auto entity_string = write_token_entities(entities);
			new_asset->entityString = allocator.duplicate_string(entity_string);
			new_asset->numEntityChars = static_cast<int>(entity_string.size());

			convert_triggers(asset->trigger, new_asset->trigger, allocator);
			convert_spawns(asset->spawnList, new_asset->spawnList, allocator);

			if (asset->clientTrigger.trigger.count)
			{
				ZONETOOL_WARNING("mapents \"%s\": %u client triggers are not converted", asset->name, asset->clientTrigger.trigger.count);
			}
			if (asset->splineList.splineCount)
			{
				ZONETOOL_WARNING("mapents \"%s\": %u splines are not converted", asset->name, asset->splineList.splineCount);
			}

			ZONETOOL_INFO("mapents \"%s\": %zu entities, %u triggers, %u spawns", asset->name, entities.size(), asset->trigger.count,
				asset->spawnList.spawnsCount);
			return new_asset;
		}
	}

	void dump(clipMap_t* asset)
	{
		pending_clipmap = asset;
	}

	void dump_map_ents(MapEnts* asset)
	{
		pending_map_ents = asset;
	}

	namespace
	{
		constexpr const char* level_net_const_string_tags[target::NETCONSTSTRINGTYPE_ASSET_COUNT]
		{
			"mdl", "mat", "rmb", "veh", "vfx", "loc", "snd", "sbx", "snl", "shk", "mnu", "tag",
			"hic", "nps", "mic", "sel", "wep", "att", "hnt", "anm", "fxt", "acl", "lui", "lsr",
		};

		constexpr const char* gametype_models[]
		{
			"com_bomb_objective",
			"com_bomb_objective_d",
			"com_cellphone_on",
			"com_plasticcase_beige_big",
			"h1_flag_mp_ctf_arab_blue",
			"h1_flag_mp_ctf_arab_red",
			"laptop_toughbook_01_open",
		};

		struct scriptable_visual
		{
			XModel* model;
			XAnimParts* animation;
			const char* sound;
		};

		scriptable_visual find_scriptable_visual(const ScriptableDef* def)
		{
			scriptable_visual result{};
			for (auto p = 0u; def && def->parts && p < def->numParts; p++)
			{
				const auto& part = def->parts[p];
				if (!part.states || !part.numStates)
				{
					continue;
				}

				const auto& state = part.states[0].base;
				for (auto e = 0u; state.events && e < state.numEvents; e++)
				{
					const auto& event = state.events[e];
					if (event.type == Scriptable_EventType_Model && !result.model)
					{
						result.model = event.data.model.model;
					}
					else if (event.type == Scriptable_EventType_Animation && !result.animation)
					{
						result.animation = event.data.animation.animation;
					}
					else if (event.type == Scriptable_EventType_Sound && !result.sound && event.data.sound.soundAlias && *event.data.sound.soundAlias)
					{
						result.sound = event.data.sound.soundAlias;
					}
				}
			}

			return result;
		}

		std::string format_vec3(const vec3_t& value)
		{
			return std::format("{} {} {}", value[0], value[1], value[2]);
		}

		std::unordered_set<unsigned int> append_scriptable_models(const MapEnts* ents, std::vector<entity>& entities)
		{
			const auto& scriptables = ents->scriptableMapEnts;
			std::unordered_set<unsigned int> converted_instances;
			auto converted = 0u;
			auto animated = 0u;
			for (auto i = 0u; scriptables.instances && i < scriptables.totalInstanceCount; i++)
			{
				const auto& context = scriptables.instances[i].contextHeader.context;
				const auto visual = find_scriptable_visual(context.def);
				if (!visual.model || !visual.model->name)
				{
					continue;
				}

				xmodel::dump_used(visual.model->name);
				entity model_entity = {
					{"classname", "script_model"},
					{"model", visual.model->name},
					{"origin", format_vec3(context.initialOrigin)},
					{"angles", format_vec3(context.initialAngles)},
				};

				if (visual.animation && visual.animation->name && xanim::dump_used(visual.animation->name))
				{
					model_entity.emplace_back("targetname", "iw7_scriptable_anim");
					model_entity.emplace_back("script_noteworthy", visual.animation->name);
					if (visual.sound && sound::dump_used(visual.sound))
					{
						model_entity.emplace_back("script_sound", visual.sound);
					}
					animations.insert(visual.animation->name);
					animated++;
				}

				entities.push_back(std::move(model_entity));
				converted_instances.insert(i);
				converted++;
			}

			ZONETOOL_INFO("mapents: %u of %u scriptable instances converted to script_model, %u animated", converted, scriptables.totalInstanceCount, animated);
			return converted_instances;
		}

		std::string quat_to_angles(const vec4_t& quat)
		{
			const auto x = quat[0];
			const auto y = quat[1];
			const auto z = quat[2];
			const auto w = quat[3];

			float axis[3][3];
			axis[0][0] = 1.0f - 2.0f * (y * y + z * z);
			axis[0][1] = 2.0f * (x * y + z * w);
			axis[0][2] = 2.0f * (x * z - y * w);
			axis[1][0] = 2.0f * (x * y - z * w);
			axis[1][1] = 1.0f - 2.0f * (x * x + z * z);
			axis[1][2] = 2.0f * (y * z + x * w);
			axis[2][0] = 2.0f * (x * z + y * w);
			axis[2][1] = 2.0f * (y * z - x * w);
			axis[2][2] = 1.0f - 2.0f * (x * x + y * y);

			vec3_t angles{};
			AxisToAngles(axis, angles);
			return format_vec3(angles);
		}

		void append_dynent_models(const MapEnts* ents, const std::unordered_set<unsigned int>& converted_instances, std::vector<entity>& entities)
		{
			std::map<int, unsigned int> converted;
			for (auto list = 0; list < 2; list++)
			{
				for (auto i = 0; ents->dynEntDefList[list] && i < ents->dynEntCount[list]; i++)
				{
					const auto& def = ents->dynEntDefList[list][i];
					if (!def.baseModel || !def.baseModel->name)
					{
						continue;
					}

					if (def.type == DYNENT_TYPE_SCRIPTABLEINST && def.instanceIndex >= 0 && converted_instances.contains(def.instanceIndex))
					{
						continue;
					}

					xmodel::dump_used(def.baseModel->name);
					entities.push_back({
						{"classname", "script_model"},
						{"model", def.baseModel->name},
						{"origin", format_vec3(def.initialPose.origin)},
						{"angles", quat_to_angles(def.initialPose.quat)},
					});
					converted[def.type]++;
				}
			}

			for (const auto& [type, count] : converted)
			{
				ZONETOOL_WARNING("mapents: %u dynents of type %d converted to static script_model, IW7 has no H1 physics preset for them", count, type);
			}
		}

		void dump_level_net_const_strings(const std::vector<entity>& entities)
		{
			std::set<std::string> models(std::begin(gametype_models), std::end(gametype_models));
			for (const auto& ent : entities)
			{
				for (const auto& [key, value] : ent)
				{
					if (key == "model" && !value.empty() && !value.starts_with('*'))
					{
						models.insert(value);
					}
				}
			}

			std::vector<const char*> model_list;
			for (const auto& model : models)
			{
				model_list.push_back(model.data());
			}

			for (auto type = 0; type < target::NETCONSTSTRINGTYPE_ASSET_COUNT; type++)
			{
				const auto name = std::format("ncs_{}_level", level_net_const_string_tags[type]);

				target::NetConstStrings asset{};
				asset.name = name.data();
				asset.stringType = static_cast<target::NetConstStringType>(type);
				asset.sourceType = target::NETCONSTSTRINGSOURCE_MAP;
				if (type == target::NETCONSTSTRINGTYPE_XMODEL)
				{
					asset.entryCount = static_cast<unsigned int>(model_list.size());
					asset.stringList = model_list.data();
				}

				target::net_const_strings::dump(&asset);
				add_csv_row("netconststrings", name);
			}
		}
	}

	std::vector<std::string> scriptable_animations()
	{
		return {animations.begin(), animations.end()};
	}

	void finish()
	{
		animations.clear();
		auto* ents = pending_map_ents ? pending_map_ents : pending_clipmap ? pending_clipmap->mapEnts : nullptr;
		utils::memory::allocator allocator;

		std::vector<entity> entities;
		if (ents && ents->entityString)
		{
			entities = read_entities(ents);
			const auto converted_instances = append_scriptable_models(ents, entities);
			append_dynent_models(ents, converted_instances, entities);
			target::map_ents::dump(convert_map_ents(ents, entities, allocator));
			add_csv_row("map_ents", ents->name);
			dump_level_net_const_strings(entities);
		}

		if (pending_clipmap)
		{
			auto* converted = convert(pending_clipmap, ents, allocator);
			target::clip_map::dump(converted);
			add_csv_row("col_map_mp", converted->name);

			const auto named_entities = write_named_entities(entities);
			auto* physworld = target::phys_world::generate(converted, named_entities.data(), allocator);
			target::phys_world::dump(physworld);
			add_csv_row("phys_worldmap", physworld->name);
		}

		pending_clipmap = nullptr;
		pending_map_ents = nullptr;
	}
}
