#include <std_include.hpp>
#include "model_surfaces.hpp"

#include "surfaces.hpp"
#include "../material.hpp"
#include "../wind.hpp"
#include "../world_light.hpp"

#include <t7_iw7/assets/navmesh.hpp>
#include <t7_iw7/assets/world_material.hpp>
#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_mesh.hpp>

namespace zonetool::t7::converter::h1::gfxworld
{
	namespace
	{
		namespace stage = zonetool::t7::converter::iw7;

		constexpr auto max_grid_lit_radius = 256.0f;
		constexpr auto max_lod_surfaces = 16; // buildzone turns more into script models

		using lod_mesh = std::pair<XModelMesh*, std::vector<const Material*>>;

		bool needs_surfaces(const GfxStaticModelDrawInst& inst, const std::vector<lod_mesh>& lods)
		{
			const auto is_large = inst.model->radius * inst.placement.scale > max_grid_lit_radius;
			return is_large || std::ranges::any_of(lods, [](const lod_mesh& lod) { return lod.first->numSurfs > max_lod_surfaces; });
		}

		std::vector<target::GfxWorldVertex> convert_vertices(const std::vector<zonetool::iw7::GfxWorldVertex>& source)
		{
			static_assert(sizeof(target::GfxWorldVertex) == sizeof(zonetool::iw7::GfxWorldVertex));
			std::vector<target::GfxWorldVertex> result(source.size());
			std::ranges::transform(source, result.begin(), [](const zonetool::iw7::GfxWorldVertex& vertex)
			{
				return std::bit_cast<target::GfxWorldVertex>(vertex);
			});

			return result;
		}

		using skin_matrix = std::array<float, 12>;

		std::vector<skin_matrix> get_pose(const GfxStaticModelDrawInst& inst, XModelMesh* mesh)
		{
			std::vector<skin_matrix> pose;
			for (const auto& bone : std::span(inst.posedBones, inst.posedBones ? inst.numPosedBones : 0))
			{
				std::memcpy(pose.emplace_back().data(), bone.m, sizeof(skin_matrix));
			}

			auto is_complete = true;
			stage::xmodel_mesh::for_each_vertex(mesh, [&](const float*, const stage::xmodel_mesh::vertex_bones& vertex)
			{
				is_complete &= std::ranges::all_of(std::span(vertex.bone).first(vertex.count), [&](const std::uint16_t bone)
				{
					return bone < pose.size();
				});
			});

			return is_complete ? pose : std::vector<skin_matrix>{};
		}

		std::vector<skin_matrix> get_rest_pose(XModelMesh* mesh) // empty: no surface is skinned
		{
			constexpr skin_matrix rest{1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
			if (std::ranges::none_of(std::span(mesh->surfs, mesh->numSurfs), [](const auto& surf) { return (surf.flags & XSURFACE_FLAG_SKINNED) != 0; }))
			{
				return {};
			}

			std::size_t count = 0;
			stage::xmodel_mesh::for_each_vertex(mesh, [&](const float*, const stage::xmodel_mesh::vertex_bones& vertex)
			{
				for (const auto bone : std::span(vertex.bone).first(vertex.count))
				{
					count = std::max<std::size_t>(count, bone + 1u);
				}
			});

			return std::vector<skin_matrix>(count, rest);
		}

		target::GfxWorldVertex convert_posed_vertex(const zonetool::iw7::GfxPackedVertex& source)
		{
			target::GfxWorldVertex vertex{};
			std::ranges::copy(source.xyz, vertex.xyz);
			vertex.binormalSign = source.tangent.packed >> 30 ? -1.0f : 1.0f;
			std::memcpy(vertex.color.array, source.color.array, sizeof(vertex.color.array));
			vertex.texCoord[0] = half_float::half_to_float(static_cast<std::uint16_t>(source.texCoord.packed & 0xFFFF));
			vertex.texCoord[1] = half_float::half_to_float(static_cast<std::uint16_t>(source.texCoord.packed >> 16));
			vertex.normal.packed = source.normal.packed;
			vertex.tangent.packed = source.tangent.packed;
			return vertex;
		}

		bool add_geometry(const GfxStaticModelDrawInst& inst, XModelMesh* mesh, const unsigned int index, const std::vector<skin_matrix>& pose,
			world_surface& surface)
		{
			const auto& placement = inst.placement;
			if (pose.empty())
			{
				std::vector<zonetool::iw7::GfxWorldVertex> vertices;
				const auto added = stage::xmodel_mesh::append_placed_world(mesh, index, 0, mesh->surfs[index].triCount, placement.origin, placement.axis,
					placement.scale, vertices, surface.indices, std::numeric_limits<unsigned short>::max());
				surface.vertices = convert_vertices(vertices);
				return added;
			}

			constexpr float center[3]{};
			std::vector<zonetool::iw7::GfxPackedVertex> vertices;
			std::vector<zonetool::iw7::Face> faces;
			if (!stage::xmodel_mesh::append_posed(mesh, index, {}, pose, placement.origin, placement.axis, placement.scale, center, vertices, faces))
			{
				return false;
			}

			std::ranges::transform(vertices, std::back_inserter(surface.vertices), convert_posed_vertex);
			for (const auto& face : faces)
			{
				surface.indices.insert(surface.indices.end(), {face.v1, face.v2, face.v3});
			}

			return true;
		}

		const lod_mesh& find_nearest_lod(const GfxStaticModelDrawInst& inst, const std::vector<lod_mesh>& lods, const play_area& area) // the best one that BO3 draws
		{
			if (lods.size() != stage::xmodel::lod_count(inst.model))
			{
				return lods.front();
			}

			const auto distance = area.distance(inst.center) / inst.placement.scale;
			auto lod = 0u;
			while (lod + 1 < lods.size() && distance > stage::xmodel::lod_dist(inst.model, lod))
			{
				lod++;
			}

			return lods[lod];
		}

		std::size_t count_triangles(const lod_mesh& lod, const bool cutout_only)
		{
			std::size_t count = 0;
			const auto& [mesh, materials] = lod;
			for (auto i = 0u; i < materials.size(); i++)
			{
				count += materials[i] && (!cutout_only || material::has_cutouts(materials[i])) ? mesh->surfs[i].triCount : 0u;
			}

			return count;
		}

		void add_wind(const GfxStaticModelDrawInst& inst, const Material* material, world_surface& surface) // the vertex keeps what BO3 reads from the model
		{
			const auto wind = wind::find(material, false);
			if (!wind)
			{
				return;
			}

			const auto& placement = inst.placement;
			for (auto& vertex : surface.vertices)
			{
				if (wind->motion == shader_join::wind_motion::flag)
				{
					vertex.binormalSign *= placement.scale;
					continue;
				}

				float position[3]{};
				for (auto axis = 0; axis < 3; axis++)
				{
					for (auto i = 0; i < 3; i++)
					{
						position[axis] += (vertex.xyz[i] - placement.origin[i]) * placement.axis[axis][i] / placement.scale;
					}
				}

				const auto packed = shader_join::pack_model_space(position, placement.origin, vertex.color.array, vertex.binormalSign);
				std::ranges::copy(packed.color, vertex.color.array);
				vertex.binormalSign = packed.binormal_sign;
			}
		}
	}

	std::string get_world_material_name(const Material* material)
	{
		const std::string_view name = material->name;
		return std::format("mopw/{}", name.substr(name.find('/') + 1));
	}

	play_area::play_area(const NavMeshData* navmesh)
	{
		constexpr auto spacing = 128.0f;
		std::set<std::array<int, 3>> cells;
		for (const auto& vertex : navmesh ? stage::navmesh::get_walk_mesh(navmesh).vertices : std::vector<std::array<float, 3>>{})
		{
			if (cells.insert({static_cast<int>(vertex[0] / spacing), static_cast<int>(vertex[1] / spacing), static_cast<int>(vertex[2] / spacing)}).second)
			{
				this->points_.emplace_back(vertex);
			}
		}
	}

	float play_area::distance(const float (&origin)[3]) const
	{
		constexpr auto reach = 512.0f; // around a walkable point
		return std::max(this->nearest(origin) - reach, 0.0f);
	}

	float play_area::nearest(const float (&origin)[3]) const
	{
		auto nearest = this->points_.empty() ? 0.0f : std::numeric_limits<float>::max();
		for (const auto& point : this->points_)
		{
			nearest = std::min(nearest, std::hypot(point[0] - origin[0], point[1] - origin[1], point[2] - origin[2]));
		}

		return nearest;
	}

	std::unordered_set<const XModel*> find_repeated_foliage(const GfxWorld* world, const play_area& area)
	{
		constexpr std::size_t max_copied_triangles = 200'000;
		std::unordered_map<const XModel*, std::size_t> copied;
		for (const auto& inst : std::span(world->dpvs.smodelDrawInsts, world->dpvs.smodelCount))
		{
			const auto lods = inst.model && inst.model->name && inst.model->name[0] != '*' && !inst.hidden && !inst.numPosedBones ? stage::xmodel::lod_meshes(inst.model) : std::vector<lod_mesh>{};
			if (!lods.empty() && needs_surfaces(inst, lods))
			{
				copied[inst.model] += count_triangles(find_nearest_lod(inst, lods, area), false);
			}
		}

		std::unordered_set<const XModel*> result;
		for (const auto& [model, triangles] : copied)
		{
			const auto lods = stage::xmodel::lod_meshes(model);
			const auto fits = std::ranges::all_of(lods, [](const lod_mesh& lod) { return lod.first->numSurfs <= max_lod_surfaces; });
			if (triangles > max_copied_triangles && fits && count_triangles(lods.front(), true) * 2 > count_triangles(lods.front(), false))
			{
				ZONETOOL_INFO("GfxWorld static models: \"%s\" stays a model, its copies have %zu triangles", model->name, triangles);
				result.insert(model);
			}
		}

		return result;
	}

	std::unordered_set<unsigned int> find_unevenly_lit(const world_build& build, const play_area& area, const std::unordered_set<const XModel*>& foliage)
	{
		constexpr auto min_radius = 32.0f;
		constexpr auto min_error = 0.25f;
		constexpr std::size_t max_triangles = 300'000;
		constexpr std::size_t max_surfaces = 3'000;
		const std::span placed(build.source.gfx_world->dpvs.smodelDrawInsts, build.source.gfx_world->dpvs.smodelCount);
		std::vector<unsigned int> candidates;
		for (auto i = 0u; i < placed.size(); i++)
		{
			const auto& inst = placed[i];
			const auto is_static = inst.model && inst.model->name && inst.model->name[0] != '*' && !inst.hidden && !inst.targetname && !inst.sanim && !inst.numPosedBones;
			if (!is_static || foliage.contains(inst.model) || inst.model->radius * inst.placement.scale < min_radius || area.distance(inst.center) > 0.0f)
			{
				continue;
			}

			const auto lods = stage::xmodel::lod_meshes(inst.model);
			if (!lods.empty() && !needs_surfaces(inst, lods) && count_triangles(lods.front(), true) * 2 <= count_triangles(lods.front(), false))
			{
				candidates.emplace_back(i);
			}
		}

		const auto errors = world_light::measure_model_errors(build, candidates);
		std::vector<std::size_t> order(candidates.size());
		std::iota(order.begin(), order.end(), std::size_t{});
		const auto get_weight = [&](const std::size_t i)
		{
			const auto& inst = placed[candidates[i]];
			const auto radius = inst.model->radius * inst.placement.scale;
			const auto triangles = count_triangles(stage::xmodel::lod_meshes(inst.model).front(), false);
			return errors[i] * radius * radius / static_cast<float>(std::max<std::size_t>(triangles, 1));
		};
		std::vector<float> weights(candidates.size());
		std::ranges::transform(order, weights.begin(), get_weight);
		std::ranges::stable_sort(order, std::ranges::greater{}, [&](const std::size_t i) { return weights[i]; });

		std::unordered_set<unsigned int> result;
		std::size_t triangles = 0, surfaces = 0, uneven = 0;
		for (const auto i : order)
		{
			if (errors[i] < min_error)
			{
				continue;
			}

			uneven++;
			const auto lods = stage::xmodel::lod_meshes(placed[candidates[i]].model);
			const auto added = count_triangles(lods.front(), false);
			if (triangles + added <= max_triangles && surfaces + lods.front().second.size() <= max_surfaces)
			{
				triangles += added;
				surfaces += lods.front().second.size();
				result.insert(candidates[i]);
			}
		}

		ZONETOOL_INFO("GfxWorld static models: %zu of %zu have uneven light, %zu get a lightmap (%zu triangles)", uneven, candidates.size(), result.size(), triangles);
		return result;
	}

	bool add_model_surfaces(world_build& build, const GfxStaticModelDrawInst& inst, const play_area& area, const bool is_unevenly_lit)
	{
		const auto lods = inst.targetname || inst.sanim ? std::vector<lod_mesh>{} : stage::xmodel::lod_meshes(inst.model);
		if (lods.empty() || (!inst.numPosedBones && !is_unevenly_lit && !needs_surfaces(inst, lods)))
		{
			return false;
		}

		const auto& [mesh, materials] = find_nearest_lod(inst, lods, area);
		const auto pose = inst.numPosedBones ? get_pose(inst, mesh) : get_rest_pose(mesh);
		if (inst.numPosedBones && pose.empty())
		{
			return false;
		}

		std::vector<world_surface> surfaces;
		for (auto i = 0u; i < materials.size(); i++)
		{
			if (!materials[i])
			{
				return false;
			}

			world_surface surface{};
			if (!add_geometry(inst, mesh, i, pose, surface))
			{
				return false;
			}

			add_wind(inst, materials[i], surface);
			surface.material = material::use(materials[i], get_world_material_name(materials[i]), false);
			surface.source_material = materials[i];
			surface.decal_layer = materials[i]->info.layerSortDecal;
			surface.casts_sun_shadow = !(inst.flags & STATIC_MODEL_CASTS_NO_SHADOW) && casts_shadow(materials[i]);
			if (!surface.indices.empty())
			{
				surfaces.emplace_back(std::move(surface));
			}
		}

		std::ranges::move(surfaces, std::back_inserter(build.surfaces));
		return true;
	}
}
