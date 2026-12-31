#include <std_include.hpp>

#include "../include.hpp"
#include "comworld.hpp"

namespace zonetool::iw8::converter::iw9::comworld
{
	namespace
	{
		namespace target = zonetool::iw9;

		unsigned int last_sun_light(const ComWorld* asset, const GfxWorld* world)
		{
			if (world)
			{
				return world->lastSunPrimaryLightIndex;
			}

			auto last_sun = 0u;
			while (last_sun + 1 < asset->primaryLightCount && asset->primaryLights[last_sun + 1].type == GFX_LIGHT_TYPE_DIR)
			{
				last_sun++;
			}

			ZONETOOL_WARNING("comworld \"%s\": no gfxworld is loaded, the last sun light %u comes from the light types", asset->name, last_sun);
			return last_sun;
		}

		void convert_light(const ComPrimaryLight& source, target::ComPrimaryLight& light, target::GfxLightDef* def)
		{
			light.type = source.type;
			light.canUseShadowMap = source.canUseShadowMap;
			light.needsDynamicShadows = source.needsDynamicShadows;
			light.shadowPriority = 0;
			light.isVolumetric = source.isVolumetric; // TODO: re-verify
			light.unknown7 = 1;
			light.intensity = source.intensity;
			if (source.type == GFX_LIGHT_TYPE_SPOT || source.type == GFX_LIGHT_TYPE_OMNI)
			{
				const auto bulb_len = std::sqrt(source.bulbLength[0] * source.bulbLength[0]
					+ source.bulbLength[1] * source.bulbLength[1]
					+ source.bulbLength[2] * source.bulbLength[2]);
				if (bulb_len > 0.0f)
				{
					light.intensity /= 1.0f + bulb_len / std::max(source.bulbRadius, 1.0f);
				}
			}
			std::memcpy(light.colorLinearSrgb, source.colorLinearSrgb, sizeof(vec3_t));
			std::memcpy(light.dir, source.dir, sizeof(vec3_t));
			std::memcpy(light.up, source.up, sizeof(vec3_t));
			std::memcpy(light.origin, source.origin, sizeof(vec3_t));
			light.radius = source.radius;
			light.unknown4C[0] = 0.0f;
			light.unknown4C[1] = 1.0f;
			light.bulbRadius = source.bulbRadius;
			std::memcpy(light.bulbLength, source.bulbLength, sizeof(vec3_t));
			light.cosHalfFovOuter = source.cosHalfFovOuter;
			light.cosHalfFovInner = source.cosHalfFovInner;
			light.shadowNearPlaneBias = source.shadowNearPlaneBias;
			light.cosHalfFovCollimation = source.cosHalfFovCollimation;
			if (source.type == GFX_LIGHT_TYPE_SPOT || source.type == GFX_LIGHT_TYPE_OMNI)
			{
				light.unknown88 = 0.05f;
				light.unknown8C = 0.2f;
				light.unknown90 = 0.2f;
				light.distanceFalloff = source.distanceFalloff;
				light.fadeStartDistance = 50000.0f;
				light.fadeLength = 50.0f;
			}
			else
			{
				light.distanceFalloff = 0.1f;
			}
			light.rotationLimit = source.rotationLimit;
			light.translationLimit = source.translationLimit;
			light.def = def;
			light.filterStateIndex = 0xFF; // no state filter (0x1FEA6F0)
		}

		void convert_light_frustums(const GfxWorld* world, target::ComWorld& converted, utils::memory::allocator& allocator)
		{
			converted.lightViewFrustums = allocator.allocate_array<target::ComLightViewFrustum>(converted.primaryLightCount);
			if (!world || !world->lightViewFrustums)
			{
				return;
			}

			for (auto i = 0u; i < converted.primaryLightCount && i < world->primaryLightCount; i++)
			{
				const auto& frustum = world->lightViewFrustums[i];
				auto& result = converted.lightViewFrustums[i];
				result.planeCount = frustum.planeCount;
				result.indexCount = frustum.indexCount;
				result.vertexCount = frustum.vertexCount;
				result.planes = frustum.planes;
				result.indices = frustum.indices;
				result.vertices = frustum.vertices;
			}
		}

		unsigned short quantize(const float value, const float mid, const float half)
		{
			if (half <= 0.0f)
			{
				return 0x7FFF;
			}

			const auto unit = std::clamp((value - mid) / half * 0.5f + 0.5f, 0.0f, 1.0f);
			return static_cast<unsigned short>(std::lround(unit * 65535.0f));
		}

		unsigned short pack_inward_normal(const std::array<float, 3>& normal)
		{
			const auto length = std::fabs(normal[0]) + std::fabs(normal[1]) + std::fabs(normal[2]);
			if (length < 1e-12f)
			{
				return 0x8080;
			}

			auto x = normal[0] / length;
			auto y = normal[1] / length;
			if (normal[2] <= 0.0f)
			{
				const auto folded_x = (1.0f - std::fabs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
				y = (1.0f - std::fabs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
				x = folded_x;
			}

			const auto pack = [](const float value)
			{
				return static_cast<unsigned int>(std::clamp(std::lround((value + 1.0f) * 127.5f), 0l, 255l));
			};
			return static_cast<unsigned short>(pack(y) << 8 | pack(x));
		}

		void convert_light_mesh_normals(const light_mesh& mesh, target::ComLightMeshVertex* vertices)
		{
			std::vector<std::array<float, 3>> normals(mesh.vertices.size());
			for (auto i = 0u; i + 2 < mesh.indices.size(); i += 3)
			{
				const auto* triangle = &mesh.indices[i];
				if (triangle[0] >= normals.size() || triangle[1] >= normals.size() || triangle[2] >= normals.size())
				{
					continue;
				}

				std::array<float, 3> a{};
				std::array<float, 3> b{};
				for (auto k = 0; k < 3; k++)
				{
					a[k] = mesh.vertices[triangle[1]][k] - mesh.vertices[triangle[0]][k];
					b[k] = mesh.vertices[triangle[2]][k] - mesh.vertices[triangle[0]][k];
				}

				const std::array normal{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
				const auto length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
				if (length < 1e-8f)
				{
					continue;
				}

				for (auto j = 0; j < 3; j++)
				{
					for (auto k = 0; k < 3; k++)
					{
						normals[triangle[j]][k] += normal[k] / length;
					}
				}
			}

			for (auto i = 0u; i < normals.size(); i++)
			{
				vertices[i].normal = pack_inward_normal(normals[i]);
			}
		}

		std::array<float, 3> normalize(const std::array<float, 3>& value)
		{
			const auto length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
			return {value[0] / length, value[1] / length, value[2] / length};
		}

		std::array<float, 3> cross(const std::array<float, 3>& a, const std::array<float, 3>& b)
		{
			return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		}

		light_mesh source_light_mesh(const GfxWorld* world, const unsigned int light)
		{
			light_mesh mesh;
			const auto* source = world ? &world->frustumLights : nullptr;
			if (!source || !source->indicesCounts || !source->verticesCounts || light >= source->lightCount || !source->verticesCounts[light])
			{
				return mesh;
			}

			const auto* vertices = reinterpret_cast<const vec4_t*>(source->vertices) + source->verticesOffsets[light];
			for (auto i = 0u; i < source->verticesCounts[light]; i++)
			{
				mesh.vertices.push_back({vertices[i][0], vertices[i][1], vertices[i][2]});
			}

			const auto* indices = source->indices + source->indicesOffsets[light];
			mesh.indices.assign(indices, indices + source->indicesCounts[light]);
			return mesh;
		}

		light_mesh spot_light_mesh(const ComPrimaryLight& light)
		{
			constexpr auto sides = 12u;
			constexpr auto rings = 3u;
			const auto side_scale = 1.0f / std::cos(std::numbers::pi_v<float> / sides);

			const auto forward = normalize({-light.dir[0], -light.dir[1], -light.dir[2]});
			std::array<float, 3> reference{light.bulbLength[0], light.bulbLength[1], light.bulbLength[2]};
			auto side = cross(forward, reference);
			if (side[0] * side[0] + side[1] * side[1] + side[2] * side[2] < 1e-6f)
			{
				reference = std::fabs(forward[2]) < 0.9f ? std::array{0.0f, 0.0f, 1.0f} : std::array{1.0f, 0.0f, 0.0f};
				side = cross(forward, reference);
			}
			const auto up = normalize(side);
			const auto right = cross(up, forward);

			const auto cos_outer = std::clamp(light.cosHalfFovOuter, 0.01f, 0.9999f);
			const auto tan_outer = std::sqrt(1.0f - cos_outer * cos_outer) / cos_outer;
			const auto apex = light.bulbRadius / tan_outer; // cone starts at bulb width (0x4F05D40)
			const auto half_angle = std::atan(tan_outer * side_scale);
			const auto cap = (light.radius + apex) * side_scale / std::cos(half_angle / rings * 0.5f);

			light_mesh mesh;
			const auto add_vertex = [&](const float distance, const float width, const float angle)
			{
				const auto x = width * std::cos(angle);
				const auto y = width * std::sin(angle);
				const auto shift = width > 0.0f ? (x >= 0.0f ? 1.0f : -1.0f) : 0.0f;
				auto& vertex = mesh.vertices.emplace_back();
				for (auto i = 0; i < 3; i++)
				{
					vertex[i] = light.origin[i] + forward[i] * distance + right[i] * x + up[i] * y + light.bulbLength[i] * shift;
				}
			};

			const auto add_ring = [&](const float distance, const float width)
			{
				for (auto i = 0u; i < sides; i++)
				{
					add_vertex(distance, width, (static_cast<float>(i) + 0.5f) * 2.0f * std::numbers::pi_v<float> / sides);
				}
			};

			add_vertex(0.0f, 0.0f, 0.0f);
			add_ring(0.0f, std::max(apex * tan_outer * side_scale, 0.01f));
			for (auto i = 0u; i < rings; i++)
			{
				const auto angle = half_angle * static_cast<float>(rings - i) / rings;
				add_ring(cap * std::cos(angle) - apex, cap * std::sin(angle));
			}
			add_vertex(cap - apex, 0.0f, 0.0f);

			const auto last = static_cast<unsigned short>(mesh.vertices.size() - 1);
			const auto vertex_index = [](const unsigned int ring, const unsigned int index)
			{
				return static_cast<unsigned short>(1 + ring * sides + index % sides);
			};

			for (auto i = 0u; i < sides; i++)
			{
				mesh.indices.insert(mesh.indices.end(), {0, vertex_index(0, i), vertex_index(0, i + 1)});
				for (auto ring = 0u; ring < rings; ring++)
				{
					mesh.indices.insert(mesh.indices.end(), {vertex_index(ring, i), vertex_index(ring + 1, i), vertex_index(ring, i + 1)});
					mesh.indices.insert(mesh.indices.end(), {vertex_index(ring, i + 1), vertex_index(ring + 1, i), vertex_index(ring + 1, i + 1)});
				}
				mesh.indices.insert(mesh.indices.end(), {vertex_index(rings, i), last, vertex_index(rings, i + 1)});
			}

			return mesh;
		}

		light_mesh convert_light_mesh(const ComWorld* asset, const GfxWorld* world, const unsigned int index)
		{
			auto mesh = source_light_mesh(world, index);
			if (mesh.vertices.empty())
			{
				return mesh;
			}

			const auto& light = asset->primaryLights[index];
			const auto clipped = world->lightViewFrustums && world->lightViewFrustums[index].planeCount;
			if (light.type == GFX_LIGHT_TYPE_SPOT && (!clipped || light.canUseShadowMap))
			{
				return spot_light_mesh(light);
			}

			return mesh;
		}

		void convert_light_meshes(const ComWorld* asset, const GfxWorld* world, target::ComWorld& converted, utils::memory::allocator& allocator)
		{
			const auto count = converted.primaryLightCount;
			auto& meshes = converted.lightMeshes;
			meshes.lightCount = count;
			meshes.frustumIndexOffsets = allocator.allocate_array<unsigned int>(count);
			meshes.frustumVertexOffsets = allocator.allocate_array<unsigned int>(count);
			meshes.frustumIndexCounts = allocator.allocate_array<unsigned short>(count);
			meshes.frustumVertexCounts = allocator.allocate_array<unsigned short>(count);
			meshes.frustumBounds = allocator.allocate_array<target::Bounds>(count);
			meshes.volumeIndexOffsets = allocator.allocate_array<unsigned int>(count);
			meshes.volumeVertexOffsets = allocator.allocate_array<unsigned int>(count);
			meshes.volumeIndexCounts = allocator.allocate_array<unsigned short>(count);
			meshes.volumeVertexCounts = allocator.allocate_array<unsigned short>(count);
			meshes.volumeBounds = allocator.allocate_array<target::Bounds>(count);

			std::vector<unsigned short> indices;
			std::vector<target::ComLightMeshVertex> vertices;
			for (auto i = 0u; i < count; i++)
			{
				const auto mesh = convert_light_mesh(asset, world, i);
				auto& bounds = meshes.frustumBounds[i];
				bounds = light_mesh_bounds(asset, world, i);
				if (mesh.vertices.empty())
				{
					continue;
				}

				meshes.frustumIndexOffsets[i] = static_cast<unsigned int>(indices.size());
				meshes.frustumVertexOffsets[i] = static_cast<unsigned int>(vertices.size());
				meshes.frustumIndexCounts[i] = static_cast<unsigned short>(mesh.indices.size());
				meshes.frustumVertexCounts[i] = static_cast<unsigned short>(mesh.vertices.size());

				indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
				vertices.resize(vertices.size() + mesh.vertices.size());
				auto* light_vertices = &vertices[meshes.frustumVertexOffsets[i]];
				for (auto j = 0u; j < mesh.vertices.size(); j++)
				{
					for (auto k = 0; k < 3; k++)
					{
						light_vertices[j].xyz[k] = quantize(mesh.vertices[j][k], bounds.midPoint[k], bounds.halfSize[k]);
					}
				}

				convert_light_mesh_normals(mesh, light_vertices);
			}

			meshes.indexCount = static_cast<unsigned int>(indices.size());
			meshes.vertexCount = static_cast<unsigned int>(vertices.size());
			meshes.indices = allocator.allocate_array<unsigned short>(meshes.indexCount);
			meshes.vertices = allocator.allocate_array<target::ComLightMeshVertex>(meshes.vertexCount);
			std::ranges::copy(indices, meshes.indices);
			std::ranges::copy(vertices, meshes.vertices);

			std::copy_n(meshes.frustumIndexOffsets, count, meshes.volumeIndexOffsets);
			std::copy_n(meshes.frustumVertexOffsets, count, meshes.volumeVertexOffsets);
			std::copy_n(meshes.frustumIndexCounts, count, meshes.volumeIndexCounts);
			std::copy_n(meshes.frustumVertexCounts, count, meshes.volumeVertexCounts);
			std::copy_n(meshes.frustumBounds, count, meshes.volumeBounds);
		}

		target::GfxLightDef* convert_light_def(const GfxLightDef* asset, const int ies_index, utils::memory::allocator& allocator)
		{
			const auto converted = allocator.allocate<target::GfxLightDef>();
			converted->name = target::xhash_named(asset->name);
			converted->iesProfile = ies_index >= 0 ? allocator.duplicate_string(utils::string::to_lower(asset->iesProfile)) : nullptr;
			converted->iesIndex = ies_index;
			return converted;
		}

		std::unordered_map<std::string, target::GfxLightDef*> convert_light_defs(const ComWorld* asset, utils::memory::allocator& allocator)
		{
			std::unordered_map<std::string, target::GfxLightDef*> defs;
			const auto ies_defs = ies_light_defs(asset);
			for (auto i = 0u; i < asset->primaryLightCount; i++)
			{
				const auto* name = asset->primaryLights[i].defName;
				if (!name || !*name || defs.contains(name))
				{
					continue;
				}

				const auto* def = static_cast<GfxLightDef*>(db_find_asset(ASSET_TYPE_LIGHT_DEF, name));
				if (!def)
				{
					ZONETOOL_WARNING("comworld \"%s\": light def \"%s\" is not loaded", asset->name, name);
					continue;
				}

				const auto ies = std::ranges::find(ies_defs, def);
				const auto ies_index = ies == ies_defs.end() ? -1 : static_cast<int>(ies - ies_defs.begin());
				defs[name] = convert_light_def(def, ies_index, allocator);
			}

			return defs;
		}

		void convert_umbra_gates(const ComWorld* asset, target::ComWorld& converted, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(converted.umbraGateInitialStates) == sizeof(asset->umbraGateInitialStates));

			converted.numUmbraGates = asset->numUmbraGates;
			converted.umbraGateNames = asset->numUmbraGates ? allocator.allocate_array<const char*>(asset->numUmbraGates) : nullptr;
			for (auto i = 0u; i < asset->numUmbraGates; i++)
			{
				converted.umbraGateNames[i] = asset->umbraGateNames[i];
			}

			std::memcpy(converted.umbraGateInitialStates, asset->umbraGateInitialStates, sizeof(converted.umbraGateInitialStates));
		}
	}

	std::vector<const GfxLightDef*> ies_light_defs(const ComWorld* asset)
	{
		std::vector<const GfxLightDef*> defs;
		for (auto i = 0u; asset && i < asset->primaryLightCount; i++)
		{
			const auto* name = asset->primaryLights[i].defName;
			const auto* def = name && *name ? static_cast<GfxLightDef*>(db_find_asset(ASSET_TYPE_LIGHT_DEF, name)) : nullptr;
			if (def && def->iesProfile && *def->iesProfile && std::ranges::find(defs, def) == defs.end())
			{
				defs.emplace_back(def);
			}
		}

		return defs;
	}

	zonetool::iw9::Bounds light_mesh_bounds(const ComWorld* asset, const GfxWorld* world, const unsigned int light)
	{
		zonetool::iw9::Bounds bounds{};
		bounds.halfSize[0] = bounds.halfSize[1] = bounds.halfSize[2] = -FLT_MAX;

		const auto mesh = convert_light_mesh(asset, world, light);
		if (mesh.vertices.empty())
		{
			return bounds;
		}

		vec3_t mins{FLT_MAX, FLT_MAX, FLT_MAX};
		vec3_t maxs{-FLT_MAX, -FLT_MAX, -FLT_MAX};
		for (const auto& vertex : mesh.vertices)
		{
			for (auto j = 0; j < 3; j++)
			{
				mins[j] = std::min(mins[j], vertex[j]);
				maxs[j] = std::max(maxs[j], vertex[j]);
			}
		}

		for (auto j = 0; j < 3; j++)
		{
			bounds.midPoint[j] = (mins[j] + maxs[j]) * 0.5f;
			bounds.halfSize[j] = (maxs[j] - mins[j]) * 0.5f;
		}

		return bounds;
	}

	std::vector<unsigned int> light_tree_lights(const ComWorld* asset, const GfxWorld* world)
	{
		std::vector<unsigned int> lights;
		const auto last_sun = last_sun_light(asset, world);
		for (auto i = last_sun + 1; i < asset->primaryLightCount; i++)
		{
			if (light_mesh_bounds(asset, world, i).halfSize[0] >= 0.0f)
			{
				lights.emplace_back(i);
			}
		}

		return lights;
	}

	zonetool::iw9::ComWorld* convert(ComWorld* asset, utils::memory::allocator& allocator)
	{
		static_assert(sizeof(target::ComWorld::unknown8) == offsetof(ComWorld, primaryLightCount) - offsetof(ComWorld, isInUse));

		const auto* world = static_cast<GfxWorld*>(db_find_asset(ASSET_TYPE_GFXWORLD, asset->name));
		const auto defs = convert_light_defs(asset, allocator);

		const auto converted = allocator.allocate<target::ComWorld>();
		converted->name = target::xhash_named(map_name(asset->name));
		std::memcpy(converted->unknown8, &asset->isInUse, sizeof(converted->unknown8));

		converted->totalPrimaryLightCount = asset->primaryLightCount;
		converted->primaryLightCount = asset->primaryLightCount;
		converted->primaryLights = allocator.allocate_array<target::ComPrimaryLight>(asset->primaryLightCount);
		converted->unknownF0 = allocator.allocate_array<target::ComPrimaryLight>(asset->primaryLightCount);
		converted->primaryLightIndices = allocator.allocate_array<unsigned short>(asset->primaryLightCount);
		for (auto i = 0u; i < asset->primaryLightCount; i++)
		{
			const auto* def_name = asset->primaryLights[i].defName;
			const auto def = def_name && defs.contains(def_name) ? defs.at(def_name) : nullptr;
			convert_light(asset->primaryLights[i], converted->primaryLights[i], def);
			converted->unknownF0[i] = converted->primaryLights[i];
			converted->primaryLightIndices[i] = static_cast<unsigned short>(i);
		}

		convert_light_frustums(world, *converted, allocator);
		convert_light_meshes(asset, world, *converted, allocator);

		converted->scriptablePrimaryLightCount = asset->scriptablePrimaryLightCount;
		converted->firstScriptablePrimaryLight = asset->firstScriptablePrimaryLight;
		converted->firstScriptableResidentLight = asset->scriptablePrimaryLightCount ? asset->firstScriptablePrimaryLight : 0xFFFFFFFF;
		converted->lightTreeBits = allocator.allocate_array<unsigned int>((asset->primaryLightCount + 31) >> 5);
		const auto tree_lights = light_tree_lights(asset, world);
		for (const auto light : tree_lights)
		{
			converted->lightTreeBits[light >> 5] |= 1u << (light & 31);
		}

		converted->transientTableSize = asset->transientTableSize;
		converted->transientTable = asset->transientTable;
		converted->changeListInfo.changeListNumber = asset->changeListInfo.changeListNumber;
		converted->changeListInfo.time = asset->changeListInfo.time;
		converted->changeListInfo.userName = asset->changeListInfo.userName;
		convert_umbra_gates(asset, *converted, allocator);

		ZONETOOL_INFO("comworld \"%s\": %u resident primary lights, %zu in the light tree, %zu light defs", asset->name,
			asset->primaryLightCount, tree_lights.size(), defs.size());
		return converted;
	}

	void dump(ComWorld* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		zonetool::iw9::com_world::dump(converted);
		add_csv_row("com_map", map_name(asset->name));

		std::vector<target::GfxLightDef*> defs;
		for (auto i = 0u; i < converted->primaryLightCount; i++)
		{
			const auto def = converted->primaryLights[i].def;
			if (def && std::ranges::find(defs, def) == defs.end())
			{
				defs.emplace_back(def);
				zonetool::iw9::light_def::dump(def);
				add_csv_row("lightdef", target::xhash_name(def->name));
			}
		}
	}
}
