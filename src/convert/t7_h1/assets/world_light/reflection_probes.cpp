#include <std_include.hpp>
#include "reflection_probes.hpp"
#include "../gfxworld/model_surfaces.hpp"
#include "../material.hpp"
#include "probe_volumes.hpp"
#include "../gfxworld/surfaces.hpp"

#include <formats/lighting/light_grid.hpp>
#include <iw7_h1/assets/gfximage.hpp>
#include <t7_iw7/map_common.hpp>
#include <t7_iw7/parallel.hpp>
#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_mesh.hpp>

namespace zonetool::t7::converter::h1::world_light
{
	namespace
	{
		namespace gfximage = zonetool::iw7::converter::h1::gfximage;

		constexpr auto cube_size = 128u;
		constexpr auto cube_levels = 8u;
		constexpr auto supersample = 4u;
		constexpr auto mix_steps = 3.0f;

		const GfxReflectionProbeArray& get_probe_array(const GfxWorld* world, const unsigned int volume)
		{
			return world->sunVolumes[volume].reflectionProbes[iw7::map::lighting_state()];
		}

		float get_blend_weight(const GfxConfig_ProbeBlend& blend, const vector3& position)
		{
			const auto offset = position - to_vector(blend.origin);
			const vector3 local{dot(offset, to_vector(blend.rotation[0])), dot(offset, to_vector(blend.rotation[1])), dot(offset, to_vector(blend.rotation[2]))};
			auto weight = 1.0f;
			if (blend.faceCount)
			{
				for (auto i = 0u; i < std::min<unsigned int>(blend.faceCount, std::size(blend.faces)); i++)
				{
					const auto distance = dot(local, to_vector(blend.faces[i])) - blend.faces[i][3] + (blend.negative ? 0.0f : blend.blends[i]);
					weight *= std::clamp(distance / std::max(blend.blends[i], 0.1f), 0.0f, 1.0f);
				}

				return weight;
			}

			for (auto axis = 0u; axis < 3; axis++)
			{
				const auto value = get_axis(local, axis);
				weight *= std::clamp((blend.size_max[axis] + blend.blend_maxs[axis] - value) / std::max(blend.blend_maxs[axis], 0.01f), 0.0f, 1.0f);
				weight *= std::clamp((blend.size_min[axis] + blend.blend_mins[axis] + value) / std::max(blend.blend_mins[axis], 0.01f), 0.0f, 1.0f);
			}

			return weight;
		}

		std::vector<fade_plane> get_blend_planes(const GfxConfig_ProbeBlend& blend) // of get_blend_weight
		{
			std::vector<fade_plane> result;
			const auto add = [&](const vector3& local, const float offset, const float size)
			{
				const auto normal = (to_vector(blend.rotation[0]) * local.x + to_vector(blend.rotation[1]) * local.y + to_vector(blend.rotation[2]) * local.z) * (1.0f / size);
				result.push_back({normal.x, normal.y, normal.z, offset / size - dot(normal, to_vector(blend.origin))});
			};
			for (auto i = 0u; i < std::min<unsigned int>(blend.faceCount, std::size(blend.faces)); i++)
			{
				add(to_vector(blend.faces[i]), blend.blends[i] - blend.faces[i][3], std::max(blend.blends[i], 0.1f));
			}

			for (auto axis = 0u; axis < 3 && !blend.faceCount; axis++)
			{
				const vector3 direction{axis == 0 ? 1.0f : 0.0f, axis == 1 ? 1.0f : 0.0f, axis == 2 ? 1.0f : 0.0f};
				add(direction * -1.0f, blend.size_max[axis] + blend.blend_maxs[axis], std::max(blend.blend_maxs[axis], 0.01f));
				add(direction, blend.size_min[axis] + blend.blend_mins[axis], std::max(blend.blend_mins[axis], 0.01f));
			}

			return result;
		}

		float get_probe_weight(const GfxReflectionProbeArray& array, const GfxReflectionProbe& probe, const vector3& position)
		{
			auto added = 0.0f;
			auto kept = 1.0f;
			for (auto i = 0u; i < probe.numBlends; i++)
			{
				const auto& blend = array.blends[probe.firstBlend + i];
				const auto weight = get_blend_weight(blend, position);
				if (blend.negative)
				{
					kept *= 1.0f - weight;
				}
				else
				{
					added = std::max(added, weight);
				}
			}

			return added * kept * probe.exploderFade[0];
		}

		float get_volume(const GfxConfig_Probe& config)
		{
			auto volume = 1.0f;
			for (auto axis = 0u; axis < 3; axis++)
			{
				volume *= config.size_min[axis] + config.size_max[axis];
			}

			return volume;
		}

		float get_specular_limit(const float gloss)
		{
			const auto roughness = 1.0f - gloss;
			return std::max({1.26816f, 4.568405f * std::exp2(6.85741f - 10.0f * roughness),
				4.854045f * std::exp2(7.085f - 5.0f * roughness - 50.397625f * roughness * roughness)});
		}

		float get_mean_light(const light_scene& scene, const vector3& position)
		{
			std::array<vector3, light_grid::basis_dir_count> normals;
			std::array<vector3, light_grid::basis_dir_count> light{};
			std::ranges::transform(light_grid::basis_dirs, normals.begin(), [](const auto& direction) { return to_vector(direction); });
			scene.diffuse(position, normals, light);
			auto sum = 0.0f;
			for (const auto& value : light)
			{
				sum += get_luminance(value);
			}

			return sum / (static_cast<float>(light.size()) * iw7::map::bo3_light_scale);
		}

		using axis_light = std::array<vector3, 6>; // of the directions of the cube faces

		axis_light get_axis_light(const light_scene& scene, const vector3& position, const float mean_light)
		{
			static const std::array<vector3, 6> axes{vector3{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}};
			axis_light light{};
			scene.diffuse(position, axes, light);
			for (auto& value : light)
			{
				value = value * (1.0f / iw7::map::bo3_light_scale);
				value = {std::max(value.x, 0.1f * mean_light), std::max(value.y, 0.1f * mean_light), std::max(value.z, 0.1f * mean_light)};
			}

			return light;
		}

		vector3 get_light(const axis_light& light, const vector3& direction) // the joined shaders do the same
		{
			return light[direction.x < 0.0f ? 1 : 0] * (direction.x * direction.x) + light[direction.y < 0.0f ? 3 : 2] * (direction.y * direction.y)
				+ light[direction.z < 0.0f ? 5 : 4] * (direction.z * direction.z);
		}

		std::vector<probe_plane> get_box(const GfxConfig_Probe& config) // 0x141D415B0
		{
			std::vector<probe_plane> result;
			for (auto i = 0u; i < std::min<unsigned int>(config.planeCount, std::size(config.wldClipPlanes)); i++)
			{
				result.push_back({to_vector(config.wldClipPlanes[i]), config.wldClipPlanes[i][3]});
			}

			for (auto axis = 0u; axis < 3 && !config.planeCount; axis++)
			{
				const auto half_size = (config.size_min[axis] + config.size_max[axis]) * 0.5f;
				for (const auto side : {1.0f, -1.0f})
				{
					const auto normal = to_vector(config.rotation[axis]) * side;
					result.push_back({normal, dot(normal, to_vector(config.cullOrigin)) - half_size});
				}
			}

			return result;
		}

		float get_box_reach(const std::vector<probe_plane>& box, const vector3& origin, const vector3& direction) // 1 / distance from the probe to its box (546f6b1eda)
		{
			auto reach = 0.0f;
			for (const auto& plane : box)
			{
				const auto height = std::abs(dot(plane.normal, origin) - plane.distance);
				reach = std::max(reach, -dot(plane.normal, direction) / std::max(height, 1.0f));
			}

			return reach;
		}

		vector3 get_texel_direction(const unsigned int face, const unsigned int index, const unsigned int size)
		{
			float direction[3];
			iw7::probe_lighting::face_direction(face, (static_cast<float>(index % size) + 0.5f) / static_cast<float>(size) * 2.0f - 1.0f,
				(static_cast<float>(index / size) + 0.5f) / static_cast<float>(size) * 2.0f - 1.0f, direction);
			return normalize(to_vector(direction));
		}

		vector3 filter_texel(const iw7::probe_lighting::probe_cube& cube, const float (*rotation)[3], const float level, const unsigned int face,
			const unsigned int x, const unsigned int y, const unsigned int size)
		{
			vector3 sum{};
			for (auto i = 0u; i < supersample * supersample; i++)
			{
				const auto s = (static_cast<float>(x) + (static_cast<float>(i % supersample) + 0.5f) / supersample) / static_cast<float>(size) * 2.0f - 1.0f;
				const auto t = (static_cast<float>(y) + (static_cast<float>(i / supersample) + 0.5f) / supersample) / static_cast<float>(size) * 2.0f - 1.0f;
				float raw_direction[3];
				iw7::probe_lighting::face_direction(face, s, t, raw_direction);
				auto direction = normalize(to_vector(raw_direction));
				if (rotation)
				{
					direction = {dot(direction, to_vector(rotation[0])), dot(direction, to_vector(rotation[1])), dot(direction, to_vector(rotation[2]))};
				}

				vector3 color;
				cube.sample(level, &direction.x, &color.x);
				sum = sum + color;
			}

			return sum * (1.0f / (supersample * supersample));
		}

		void write_light_level(const DirectX::ScratchImage& image, const axis_light& light, const vector3& position) // H1 reads the levels 0 to 6 only
		{
			for (auto face = 0u; face < light.size(); face++)
			{
				const auto value = light[face] * iw7::map::bo3_light_scale;
				const std::array<float, 4> pixel{value.x, value.y, value.z, get_axis(position, face / 2)};
				std::memcpy(image.GetImage(cube_levels - 1, face, 0)->pixels, pixel.data(), sizeof(pixel));
			}
		}

		void write_planes(const DirectX::ScratchImage& image, const std::vector<probe_plane>& box, const vector3& position) // the joined shaders read them in the alpha of level 6
		{
			for (std::size_t face = 0; face < 6; face++)
			{
				auto* pixels = reinterpret_cast<float*>(image.GetImage(cube_levels - 2, face, 0)->pixels);
				const auto plane = face < box.size() ? box[face] : probe_plane{};
				const auto height = dot(plane.normal, position) - plane.distance;
				const auto scale = 1.0f / std::max(std::abs(height), 1.0f);
				for (auto axis = 0u; axis < 3; axis++)
				{
					pixels[axis * 4 + 3] = get_axis(plane.normal, axis) * scale;
				}

				pixels[3 * 4 + 3] = std::copysign(1.0f, height);
			}
		}

		std::optional<DirectX::ScratchImage> convert_probe(const probe_source& source, const std::vector<std::uint8_t>& data, const GfxImage* cubes,
			const light_scene& scene)
		{
			const auto position = to_vector(source.probe->config.origin);
			const auto mean_light = std::max(get_mean_light(scene, position), 1e-4f);
			DirectX::ScratchImage image;
			if (FAILED(image.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, cube_size, cube_size, 1, cube_levels)))
			{
				return {};
			}

			const auto cube = iw7::probe_lighting::decode_probe_cube(cubes, data.data(), data.size(), source.index);
			const auto is_local = source.index != 0;
			const auto* rotation = is_local ? source.probe->config.rotation : nullptr;
			const auto exposure = source.probe->exposure;
			const auto axis_light = get_axis_light(scene, position, mean_light);
			const auto box = get_box(source.probe->config);
			for (auto level = 0u; level < cube_levels - 1; level++)
			{
				const auto gloss = std::clamp((1.0f - static_cast<float>(level) / 6.0f) * 16.0f / 17.0f, 0.0f, 1.0f); // H1 level 6 - 6 * gloss
				const auto source_level = 5.0f * (1.0f - gloss) + (is_local ? std::numbers::sqrt2_v<float> - 0.8448f : 0.0f);
				const auto scale = is_local ? exposure : std::lerp(mean_light, exposure, gloss);
				const auto limit_scale = get_specular_limit(gloss);
				const auto size = cube_size >> level;
				for (auto face = 0u; face < 6; face++)
				{
					auto* pixel = reinterpret_cast<float*>(image.GetImage(level, face, 0)->pixels);
					for (auto i = 0u; i < size * size; i++, pixel += 4)
					{
						const auto direction = get_texel_direction(face, i, size);
						const auto light = get_light(axis_light, direction);
						const auto limit = limit_scale * get_luminance(light);
						auto color = filter_texel(cube, rotation, source_level, face, i % size, i / size, size) * scale;
						if (is_local)
						{
							color = color * (limit / (limit + get_luminance(color)));
						}

						pixel[0] = std::clamp(color.x / light.x, 0.0f, 65024.0f); // H1 multiplies the cube with the baked light of this direction
						pixel[1] = std::clamp(color.y / light.y, 0.0f, 65024.0f);
						pixel[2] = std::clamp(color.z / light.z, 0.0f, 65024.0f);
						pixel[3] = is_local ? get_box_reach(box, position, direction) : 0.0f;
					}
				}
			}

			write_light_level(image, axis_light, position);
			if (is_local)
			{
				write_planes(image, box, position);
			}

			return image;
		}

		struct mixed_probe
		{
			const GfxReflectionProbe* probe;
			iw7::probe_lighting::probe_cube cube;
			std::vector<probe_plane> box;
			float share;
		};

		std::optional<DirectX::ScratchImage> convert_mix(const std::array<mixed_probe, 2>& probes, const vector3& position, const light_scene& scene)
		{
			DirectX::ScratchImage image;
			if (FAILED(image.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, cube_size, cube_size, 1, cube_levels)))
			{
				return {};
			}

			const auto axis_light = get_axis_light(scene, position, std::max(get_mean_light(scene, position), 1e-4f));
			for (auto level = 0u; level < cube_levels - 1; level++)
			{
				const auto gloss = std::clamp((1.0f - static_cast<float>(level) / 6.0f) * 16.0f / 17.0f, 0.0f, 1.0f);
				const auto source_level = 5.0f * (1.0f - gloss) + std::numbers::sqrt2_v<float> - 0.8448f;
				const auto limit_scale = get_specular_limit(gloss);
				const auto size = cube_size >> level;
				for (auto face = 0u; face < 6; face++)
				{
					auto* pixel = reinterpret_cast<float*>(image.GetImage(level, face, 0)->pixels);
					for (auto i = 0u; i < size * size; i++, pixel += 4)
					{
						const auto direction = get_texel_direction(face, i, size);
						const auto light = get_light(axis_light, direction);
						const auto limit = limit_scale * get_luminance(light);
						vector3 sum{};
						auto reach = 0.0f;
						for (const auto& source : probes)
						{
							const auto& config = source.probe->config;
							const auto distance = 1.0f / std::max(get_box_reach(source.box, position, direction), 1e-6f);
							const auto from_probe = normalize(position + direction * distance - to_vector(config.origin));
							const vector3 local{dot(from_probe, to_vector(config.rotation[0])), dot(from_probe, to_vector(config.rotation[1])), dot(from_probe, to_vector(config.rotation[2]))};
							vector3 color;
							source.cube.sample(source_level, &local.x, &color.x);
							color = color * source.probe->exposure;
							sum = sum + color * (limit / (limit + get_luminance(color)) * source.share);
							reach += source.share / distance;
						}

						pixel[0] = std::clamp(sum.x / light.x, 0.0f, 65024.0f);
						pixel[1] = std::clamp(sum.y / light.y, 0.0f, 65024.0f);
						pixel[2] = std::clamp(sum.z / light.z, 0.0f, 65024.0f);
						pixel[3] = reach;
					}
				}
			}

			write_light_level(image, axis_light, position);
			write_planes(image, std::ranges::max_element(probes, {}, &mixed_probe::share)->box, position);
			return image;
		}

		std::vector<unsigned int> find_parts(const gfxworld::world_surface& surface) // of each triangle: a vertex of its connected part
		{
			std::vector<unsigned int> parent(surface.vertices.size());
			std::iota(parent.begin(), parent.end(), 0u);
			const auto find = [&](unsigned int vertex)
			{
				while (parent[vertex] != vertex)
				{
					vertex = parent[vertex] = parent[parent[vertex]];
				}

				return vertex;
			};

			std::map<std::array<float, 3>, unsigned int> places;
			for (auto i = 0u; i < surface.vertices.size(); i++)
			{
				const auto& xyz = surface.vertices[i].xyz;
				parent[find(i)] = find(places.try_emplace({xyz[0], xyz[1], xyz[2]}, i).first->second);
			}

			for (auto i = 0u; i + 2 < surface.indices.size(); i += 3)
			{
				parent[find(surface.indices[i + 1])] = find(surface.indices[i]);
				parent[find(surface.indices[i + 2])] = find(surface.indices[i]);
			}

			std::vector<unsigned int> parts;
			for (auto i = 0u; i + 2 < surface.indices.size(); i += 3)
			{
				parts.push_back(find(surface.indices[i]));
			}

			return parts;
		}

		struct lit_triangle
		{
			unsigned int index;
			vector3 center;
			float area;
			unsigned char probe;
		};

		unsigned char get_largest(const std::vector<lit_triangle>& triangles)
		{
			std::map<unsigned char, float> areas;
			for (const auto& triangle : triangles)
			{
				areas[triangle.probe] += triangle.area;
			}

			return std::ranges::max_element(areas, {}, [](const auto& entry) { return entry.second; })->first;
		}

		lit_triangle make_triangle(const unsigned int index, const vector3& a, const vector3& b, const vector3& c, const probe_lookup& lookup)
		{
			const auto center = (a + b + c) * (1.0f / 3.0f);
			lit_triangle result{index, center, length(cross(b - a, c - a)), lookup.find(center)};
			if (lookup.probes()[result.probe].index)
			{
				return result;
			}

			const std::array corners{a, b, c};
			std::map<unsigned char, std::vector<vector3>> places;
			for (auto i = 0u; i < 3; i++) // the center can be inside another wall
			{
				for (const auto& place : {corners[i] * 0.8f + center * 0.2f, (corners[i] + corners[(i + 1) % 3]) * 0.4f + center * 0.2f})
				{
					if (const auto probe = lookup.find(place); lookup.probes()[probe].index)
					{
						places[probe].push_back(place);
					}
				}
			}

			const auto most = std::ranges::max_element(places, {}, [](const auto& entry) { return entry.second.size(); });
			if (most != places.end() && most->second.size() > 1)
			{
				result.probe = most->first;
				result.center = most->second.front();
			}

			return result;
		}

		std::map<unsigned char, std::vector<unsigned int>> group_triangles(const gfxworld::world_surface& surface, const probe_lookup& lookup)
		{
			const auto parts = find_parts(surface);
			std::map<unsigned int, std::vector<lit_triangle>> triangles;
			for (auto i = 0u; i < parts.size(); i++)
			{
				triangles[parts[i]].push_back(make_triangle(i, to_vector(surface.vertices[surface.indices[i * 3]].xyz), to_vector(surface.vertices[surface.indices[i * 3 + 1]].xyz),
					to_vector(surface.vertices[surface.indices[i * 3 + 2]].xyz), lookup));
			}

			std::map<unsigned char, std::vector<unsigned int>> groups;
			for (auto& part : triangles | std::views::values)
			{
				while (!part.empty())
				{
					const auto probe = get_largest(part);
					std::erase_if(part, [&](const lit_triangle& triangle)
					{
						const auto is_reached = triangle.probe == probe || lookup.reaches(probe, triangle.center);
						if (is_reached)
						{
							groups[probe].push_back(triangle.index);
						}

						return is_reached;
					});
				}
			}

			return groups;
		}

		unsigned char find_model_probe(const gfxworld::placed_model& model, const probe_lookup& lookup)
		{
			std::vector<lit_triangle> triangles;
			const auto meshes = iw7::xmodel::lod_meshes(model.model);
			for (auto i = 0u; !meshes.empty() && i < meshes.front().second.size(); i++)
			{
				const auto corners = iw7::xmodel_mesh::placed_triangles(meshes.front().first, i, model.origin, model.axis, model.scale);
				for (auto first = std::size_t{}; first + 8 < corners.size(); first += 9)
				{
					triangles.push_back(make_triangle(0, to_vector(&corners[first]), to_vector(&corners[first + 3]), to_vector(&corners[first + 6]), lookup));
				}
			}

			return triangles.empty() ? lookup.find(to_vector(model.lighting_origin)) : get_largest(triangles);
		}

		template <typename T>
		T* copy_array(const std::vector<T>& values, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(values.size());
			std::ranges::copy(values, result);
			return result;
		}

		convex_volume get_sun_volume(const GfxWorld* world, const unsigned int index)
		{
			convex_volume result;
			const auto& volume = world->sunVolumes[index];
			for (auto i = 0; i < volume.planeCount; i++)
			{
				const auto& plane = world->sunVolumePlanes[volume.planeStart + i];
				result.push_back({to_vector(plane), -plane[3]});
			}

			return result;
		}

		void write_probe_volumes(gfxworld::world_build& build, const probe_lookup& lookup) // models take the first probe that holds them (0x1405BA3C0)
		{
			const auto* source = build.source.gfx_world;
			auto& draw = build.world->draw;
			std::vector<target::cplane_s> planes;
			std::map<std::array<float, 4>, unsigned short> plane_index;
			const auto add_plane = [&](const probe_plane& plane)
			{
				const auto [entry, is_new] = plane_index.try_emplace({plane.normal.x, plane.normal.y, plane.normal.z, plane.distance},
					static_cast<unsigned short>(planes.size()));
				if (is_new)
				{
					planes.push_back({{plane.normal.x, plane.normal.y, plane.normal.z}, plane.distance, 3});
				}

				return entry->second;
			};

			for (auto i = 1u; i < draw.reflectionProbeCount; i++)
			{
				std::vector<target::GfxReflectionProbeVolume> volumes;
				for (const auto& [volume, index] : lookup.sources_of(static_cast<unsigned char>(i)))
				{
					const auto& array = get_probe_array(source, volume);
					const auto sun_volume = source->sunVolumeCount > 1 ? get_sun_volume(source, volume) : convex_volume{};
					for (auto part : index ? get_probe_volumes(array, array.configs[index]) : std::vector<convex_volume>(1))
					{
						part.insert(part.end(), sun_volume.begin(), sun_volume.end());
						std::vector<unsigned short> indices;
						std::ranges::transform(part, std::back_inserter(indices), add_plane);
						volumes.push_back({copy_array(indices, build.allocator), static_cast<unsigned int>(indices.size())});
					}
				}

				draw.reflectionProbeOrigins[i].probeVolumes = copy_array(volumes, build.allocator);
				draw.reflectionProbeOrigins[i].probeVolumeCount = static_cast<unsigned int>(volumes.size());
			}

			if (planes.size() > 0x10000)
			{
				throw std::runtime_error("too many planes of reflection probe volumes");
			}

			build.world->planeCount = static_cast<int>(planes.size());
			build.world->dpvsPlanes.planes = copy_array(planes, build.allocator);
			ZONETOOL_INFO("reflection probes: %zu planes of probe volumes", planes.size());
		}

		using probe_groups = std::vector<std::map<unsigned char, std::vector<unsigned int>>>; // triangles of each surface

		std::array<int, 3> get_fade_state(const probe_lookup& lookup, const vector3& position)
		{
			const auto mix = lookup.find_mix(position);
			const auto step = mix ? static_cast<int>(std::lround(mix->share * mix_steps)) : 0;
			if (step <= 0 || step >= static_cast<int>(mix_steps))
			{
				return {lookup.find(position)};
			}

			return {mix->first, mix->second, step};
		}

		target::GfxWorldVertex get_middle(const target::GfxWorldVertex& a, const target::GfxWorldVertex& b)
		{
			auto result = a;
			for (auto axis = 0u; axis < 3; axis++)
			{
				result.xyz[axis] = (a.xyz[axis] + b.xyz[axis]) * 0.5f;
			}

			for (auto channel = 0u; channel < 4; channel++)
			{
				result.color.array[channel] = static_cast<unsigned char>((a.color.array[channel] + b.color.array[channel] + 1) / 2);
			}

			for (auto axis = 0u; axis < 2; axis++)
			{
				result.texCoord[axis] = (a.texCoord[axis] + b.texCoord[axis]) * 0.5f;
				result.lmapCoord[axis] = (a.lmapCoord[axis] + b.lmapCoord[axis]) * 0.5f;
			}

			const auto mix = [](const std::uint32_t first, const std::uint32_t second)
			{
				const auto sum = unpack_direction(first) + unpack_direction(second);
				const auto direction = normalize(length(sum) > 0.01f ? sum : unpack_direction(first));
				return gfxworld::pack_unit_vector(&direction.x, first >> 30);
			};
			result.normal.packed = mix(a.normal.packed, b.normal.packed);
			result.tangent.packed = mix(a.tangent.packed, b.tangent.packed);
			return result;
		}

		bool split_edges(gfxworld::world_surface& surface, const probe_lookup& lookup) // the choice depends on the edge alone, so neighbors stay closed
		{
			constexpr auto shortest = 32.0f;
			std::map<std::pair<unsigned short, unsigned short>, std::optional<unsigned short>> middles;
			const auto vertex_count = surface.vertices.size();
			const auto find_middle = [&](const unsigned short a, const unsigned short b) -> std::optional<unsigned short>
			{
				const auto [entry, is_new] = middles.try_emplace(std::minmax(a, b));
				if (is_new)
				{
					const auto first = to_vector(surface.vertices[a].xyz), second = to_vector(surface.vertices[b].xyz);
					if (length(second - first) > shortest)
					{
						const auto middle = get_fade_state(lookup, (first + second) * 0.5f);
						if (middle != get_fade_state(lookup, first * 0.9f + second * 0.1f) || middle != get_fade_state(lookup, first * 0.1f + second * 0.9f))
						{
							entry->second = static_cast<unsigned short>(surface.vertices.size());
							surface.vertices.push_back(get_middle(surface.vertices[a], surface.vertices[b]));
						}
					}
				}

				return entry->second;
			};

			std::vector<unsigned short> indices;
			for (std::size_t first = 0; first + 2 < surface.indices.size(); first += 3)
			{
				const std::array corners{surface.indices[first], surface.indices[first + 1], surface.indices[first + 2]};
				std::array<std::optional<unsigned short>, 3> middle;
				for (auto i = 0u; i < 3; i++)
				{
					middle[i] = find_middle(corners[i], corners[(i + 1) % 3]);
				}

				if (surface.vertices.size() > std::numeric_limits<unsigned short>::max() - 3u)
				{
					surface.vertices.resize(vertex_count);
					return false;
				}

				const auto count = std::ranges::count_if(middle, [](const auto& value) { return value.has_value(); });
				const auto add = [&](const unsigned short a, const unsigned short b, const unsigned short c) { indices.insert(indices.end(), {a, b, c}); };
				if (!count)
				{
					add(corners[0], corners[1], corners[2]);
				}
				else if (count == 3)
				{
					add(corners[0], *middle[0], *middle[2]);
					add(*middle[0], corners[1], *middle[1]);
					add(*middle[2], *middle[1], corners[2]);
					add(*middle[0], *middle[1], *middle[2]);
				}
				else
				{
					const auto start = static_cast<unsigned int>(std::ranges::find_if(middle, [&](const auto& value) // one: it is split, two: it is whole
					{
						return value.has_value() == (count == 1);
					}) - middle.begin());
					const auto a = corners[start], b = corners[(start + 1) % 3], c = corners[(start + 2) % 3];
					if (count == 1)
					{
						add(a, *middle[start], c);
						add(*middle[start], b, c);
					}
					else
					{
						const auto from_b = *middle[(start + 1) % 3], from_c = *middle[(start + 2) % 3];
						add(from_c, from_b, c);
						add(a, b, from_b);
						add(a, from_b, from_c);
					}
				}
			}

			const auto is_changed = indices.size() != surface.indices.size();
			surface.indices = std::move(indices);
			return is_changed;
		}

		class contrast_meter // of two probes, 0 to 1
		{
		public:
			contrast_meter(const GfxWorld* world, const probe_lookup& lookup)
				: colors_(lookup.probes().size())
			{
				const auto& probes = lookup.probes();
				for (auto volume = 0u; volume < world->sunVolumeCount; volume++)
				{
					const auto& array = get_probe_array(world, volume);
					const auto data = iw7::probe_lighting::read_stream_buffer(array.pixelData, std::format("sun volume {} probe cubes", volume).data());
					iw7::parallel_for(static_cast<std::uint32_t>(probes.size()), [&](const std::uint32_t index, std::uint32_t)
					{
						if (probes[index].volume != volume || !probes[index].index)
						{
							return;
						}

						const auto cube = iw7::probe_lighting::decode_probe_cube(array.probeImages, data.data(), data.size(), probes[index].index);
						for (auto i = 0u; i < directions.size(); i++)
						{
							const auto& rotation = probes[index].probe->config.rotation;
							const auto& direction = directions[i];
							const vector3 local{dot(direction, to_vector(rotation[0])), dot(direction, to_vector(rotation[1])), dot(direction, to_vector(rotation[2]))};
							cube.sample(level, &local.x, &this->colors_[index][i].x);
							this->colors_[index][i] = this->colors_[index][i] * probes[index].probe->exposure;
						}
					});
				}
			}

			float measure(const unsigned char a, const unsigned char b) const
			{
				auto sum = 0.0f;
				for (auto i = 0u; i < directions.size(); i++)
				{
					const auto& first = this->colors_[a][i];
					const auto& second = this->colors_[b][i];
					const auto compare = [](const float x, const float y) { return std::abs(x - y) / std::max(x + y, 1e-6f); };
					sum += std::max({compare(first.x, second.x), compare(first.y, second.y), compare(first.z, second.z)});
				}

				return sum / static_cast<float>(directions.size());
			}

		private:
			static constexpr auto level = 3.0f;
			static inline const auto directions = []
			{
				std::array<vector3, 26> result{};
				for (auto i = 0u; i < result.size(); i++)
				{
					const auto cell = static_cast<int>(i < 13 ? i : i + 1); // without the center
					result[i] = normalize(vector3{static_cast<float>(cell % 3 - 1), static_cast<float>(cell / 3 % 3 - 1), static_cast<float>(cell / 9 - 1)});
				}

				return result;
			}();

			std::vector<std::array<vector3, 26>> colors_;
		};

		float get_fade_slope(const probe_lookup& lookup, const probe_mix& mix, const vector3& position, const std::array<vector3, 2>& axes) // share per unit on the surface
		{
			auto sum = 0.0f;
			for (const auto& axis : axes)
			{
				const std::array<vector3, 2> points{position + axis * -0.5f, position + axis * 0.5f};
				std::array<float, 2> shares{mix.share, mix.share};
				auto distance = 0.0f;
				for (auto i = 0u; i < 2; i++)
				{
					const auto other = lookup.find_mix(points[i]);
					if (other && other->first == mix.first && other->second == mix.second)
					{
						shares[i] = other->share;
						distance += 0.5f;
					}
				}

				const auto slope = distance > 0.0f ? (shares[1] - shares[0]) / distance : 0.0f;
				sum += slope * slope;
			}

			return std::sqrt(sum);
		}

		std::vector<probe_mix> add_mixes(const gfxworld::world_build& build, const probe_lookup& lookup, probe_groups& groups) // the clearest fades where players go get the free probes
		{
			constexpr auto cell_size = 512.0f;
			struct member
			{
				unsigned int surface;
				unsigned int triangle;
				int step;
				float area;
				vector3 center;
			};

			struct fade
			{
				unsigned char first{};
				unsigned char second{};
				float area{};
				float edge{}; // length without a cube
				vector3 center{};
				unsigned int cubes{};
				std::vector<member> members;
			};

			std::vector<std::vector<std::tuple<unsigned int, vector3, float, float, probe_mix>>> found(groups.size());
			iw7::parallel_for(static_cast<std::uint32_t>(groups.size()), [&](const std::uint32_t i, std::uint32_t)
			{
				const auto& surface = build.surfaces[i];
				for (const auto triangle : groups[i] | std::views::values | std::views::join)
				{
					std::array<vector3, 3> corners;
					for (auto corner = 0u; corner < 3; corner++)
					{
						corners[corner] = to_vector(surface.vertices[surface.indices[triangle * 3 + corner]].xyz);
					}

					const auto center = (corners[0] + corners[1] + corners[2]) * (1.0f / 3.0f);
					if (const auto mix = lookup.find_mix(center))
					{
						const auto normal = cross(corners[1] - corners[0], corners[2] - corners[0]);
						const auto area = length(normal);
						if (area > 0.0f)
						{
							const auto along = normalize(corners[1] - corners[0]);
							const std::array<vector3, 2> axes{along, normalize(cross(normal, along))};
							found[i].emplace_back(triangle, center, area, area * get_fade_slope(lookup, *mix, center, axes), *mix);
						}
					}
				}
			});

			std::map<std::array<int, 5>, fade> fades;
			for (auto i = 0u; i < found.size(); i++)
			{
				for (const auto& [triangle, center, area, edge, mix] : found[i])
				{
					const auto step = static_cast<int>(std::lround(mix.share * mix_steps));
					if (step <= 0 || step >= static_cast<int>(mix_steps))
					{
						continue;
					}

					auto& entry = fades[{mix.first, mix.second, static_cast<int>(std::floor(center.x / cell_size)), static_cast<int>(std::floor(center.y / cell_size)),
						static_cast<int>(std::floor(center.z / cell_size))}];
					entry.first = mix.first;
					entry.second = mix.second;
					entry.center = entry.center + center * area;
					entry.area += area;
					entry.edge += edge;
					entry.members.push_back({i, triangle, step, area, center});
				}
			}

			const contrast_meter contrasts(build.source.gfx_world, lookup);
			const gfxworld::play_area floor(build.source.navmesh);
			std::vector<std::pair<float, fade*>> order; // by the length on the screen and the contrast, squared steps 1, 2 / 4, 3 / 9
			for (auto& value : fades | std::views::values)
			{
				const auto center = value.center * (1.0f / value.area);
				constexpr auto eye_height = 60.0f, least_distance = 64.0f;
				const auto distance = std::max(floor.nearest({center.x, center.y, center.z - eye_height}), least_distance);
				const auto rank = value.edge * contrasts.measure(value.first, value.second) / distance;
				order.emplace_back(rank / 2.0f, &value);
				order.emplace_back(rank / 6.0f, &value);
			}

			std::ranges::stable_sort(order, std::greater{}, &std::pair<float, fade*>::first);
			order.resize(std::min(order.size(), 255 - lookup.probes().size()));
			for (auto* value : order | std::views::values)
			{
				value->cubes++;
			}

			std::vector<probe_mix> mixes;
			std::map<std::pair<unsigned int, unsigned int>, unsigned char> new_probes;
			for (const auto& value : fades | std::views::values)
			{
				for (auto cube = 0u; cube < value.cubes; cube++)
				{
					auto area = 0.0f;
					vector3 center{};
					for (const auto& member : value.members)
					{
						if (value.cubes == 1 || member.step == static_cast<int>(cube) + 1)
						{
							new_probes[{member.surface, member.triangle}] = static_cast<unsigned char>(lookup.probes().size() + mixes.size());
							center = center + member.center * member.area;
							area += member.area;
						}
					}

					if (area > 0.0f)
					{
						mixes.push_back({value.first, value.second, static_cast<float>(cube + 1) / static_cast<float>(value.cubes + 1), center * (1.0f / area)});
					}
				}
			}

			for (auto i = 0u; i < groups.size(); i++)
			{
				std::map<unsigned char, std::vector<unsigned int>> result;
				for (const auto& [probe, triangles] : groups[i])
				{
					for (const auto triangle : triangles)
					{
						const auto mixed = new_probes.find({i, triangle});
						result[mixed == new_probes.end() ? probe : mixed->second].push_back(triangle);
					}
				}

				groups[i] = std::move(result);
			}

			ZONETOOL_INFO("reflection probes: %zu cubes for %zu of %zu fades between probes", mixes.size(), std::ranges::count_if(fades | std::views::values, [](const fade& value) { return value.cubes > 0; }), fades.size());
			return mixes;
		}

		struct faded_part
		{
			unsigned int surface;
			unsigned char probe;
			std::string material;
			std::vector<unsigned int> triangles;
		};

		std::optional<std::pair<unsigned char, unsigned char>> find_pair(const gfxworld::world_surface& surface, const unsigned int triangle, const probe_lookup& lookup)
		{
			std::array<vector3, 4> points{};
			for (auto corner = 0u; corner < 3; corner++)
			{
				points[corner + 1] = to_vector(surface.vertices[surface.indices[triangle * 3 + corner]].xyz);
				points[0] = points[0] + points[corner + 1] * (1.0f / 3.0f);
			}

			for (const auto& point : points)
			{
				if (const auto mix = lookup.find_mix(point); mix && mix->share > 0.0f && mix->share < 1.0f)
				{
					return std::pair(mix->first, mix->second);
				}
			}

			return {};
		}

		std::vector<faded_part> take_faded_parts(gfxworld::world_build& build, const probe_lookup& lookup, probe_groups& groups) // their shader reads both cubes
		{
			struct candidate
			{
				unsigned char first;
				unsigned char second;
				std::array<fade_plane, shader_join::probe_fade_rows> planes;
				std::vector<unsigned int> triangles;
				vector3 center{};
				float area{};
				float edge{};
			};

			constexpr std::size_t max_materials = 1200;
			std::vector<std::vector<candidate>> candidates(groups.size());
			iw7::parallel_for(static_cast<std::uint32_t>(groups.size()), [&](const std::uint32_t i, std::uint32_t)
			{
				const auto& surface = build.surfaces[i];
				if (!surface.source_material || surface.is_sky)
				{
					return;
				}

				std::map<std::pair<unsigned char, unsigned char>, std::vector<unsigned int>> pairs;
				for (const auto triangle : groups[i] | std::views::values | std::views::join)
				{
					if (const auto pair = find_pair(surface, triangle, lookup))
					{
						pairs[*pair].push_back(triangle);
					}
				}

				const auto measure = [&](candidate& value, const unsigned int triangle)
				{
					std::array<vector3, 3> corners;
					for (auto corner = 0u; corner < 3; corner++)
					{
						corners[corner] = to_vector(surface.vertices[surface.indices[triangle * 3 + corner]].xyz);
					}

					const auto center = (corners[0] + corners[1] + corners[2]) * (1.0f / 3.0f);
					const auto normal = cross(corners[1] - corners[0], corners[2] - corners[0]);
					const auto area = length(normal);
					const auto mix = lookup.find_mix(center);
					if (mix && area > 0.0f)
					{
						const auto along = normalize(corners[1] - corners[0]);
						value.center = value.center + center * area;
						value.area += area;
						value.edge += area * get_fade_slope(lookup, *mix, center, {along, normalize(cross(normal, along))});
					}
				};

				for (auto& [pair, triangles] : pairs)
				{
					std::vector<vector3> positions;
					for (const auto triangle : triangles)
					{
						for (auto corner = 0u; corner < 3; corner++)
						{
							positions.push_back(to_vector(surface.vertices[surface.indices[triangle * 3 + corner]].xyz));
						}
					}

					constexpr auto half = shader_join::probe_fade_rows / 2;
					const auto first = lookup.find_planes(pair.first, positions), second = lookup.find_planes(pair.second, positions);
					if (first && second && first->size() <= half && second->size() <= half)
					{
						auto& entry = candidates[i].emplace_back(pair.first, pair.second);
						entry.planes.fill({0.0f, 0.0f, 0.0f, 1.0f});
						std::ranges::copy(*first, entry.planes.begin());
						std::ranges::copy(*second, entry.planes.begin() + half);
						entry.triangles = std::move(triangles);
						for (const auto triangle : entry.triangles)
						{
							measure(entry, triangle);
						}
					}
				}
			});

			using fade_key = std::tuple<std::string, unsigned char, std::array<fade_plane, shader_join::probe_fade_rows>>;
			const contrast_meter contrasts(build.source.gfx_world, lookup);
			const gfxworld::play_area floor(build.source.navmesh);
			std::map<std::pair<unsigned char, unsigned char>, float> pair_contrasts;
			std::map<fade_key, float> ranks;
			for (auto i = 0u; i < candidates.size(); i++)
			{
				for (const auto& value : candidates[i])
				{
					if (value.area <= 0.0f)
					{
						continue;
					}

					const auto [contrast, is_new] = pair_contrasts.try_emplace({value.first, value.second});
					if (is_new)
					{
						contrast->second = contrasts.measure(value.first, value.second);
					}

					constexpr auto eye_height = 60.0f, least_distance = 64.0f;
					const auto center = value.center * (1.0f / value.area);
					const auto distance = std::max(floor.nearest({center.x, center.y, center.z - eye_height}), least_distance);
					ranks[{build.surfaces[i].material, value.second, value.planes}] += value.edge * contrast->second / distance;
				}
			}

			std::vector<std::pair<float, const fade_key*>> order;
			for (const auto& [key, rank] : ranks)
			{
				order.emplace_back(rank, &key);
			}

			std::ranges::stable_sort(order, std::greater{}, &std::pair<float, const fade_key*>::first);
			const auto wanted = order.size();
			order.resize(std::min(wanted, max_materials));
			std::set<fade_key> chosen;
			for (const auto* key : order | std::views::values)
			{
				chosen.insert(*key);
			}

			std::vector<faded_part> parts;
			std::map<fade_key, std::string> materials;
			std::set<std::string> refused;
			std::size_t left = 0;
			for (auto i = 0u; i < candidates.size(); i++)
			{
				const auto& surface = build.surfaces[i];
				for (auto& value : candidates[i])
				{
					if (refused.contains(surface.material) || !chosen.contains({surface.material, value.second, value.planes}))
					{
						left++;
						continue;
					}

					auto [entry, is_new] = materials.try_emplace({surface.material, value.second, value.planes});
					if (is_new)
					{
						entry->second = std::format("{}_fade{}", surface.material, materials.size());
						auto is_used = false;
						try
						{
							is_used = material::use_faded(surface.source_material, surface.material, entry->second, {std::format("*reflection_probe{}", value.second), value.planes});
						}
						catch (const std::exception& e)
						{
							ZONETOOL_WARNING("Material \"%s\" has no fade between reflection cubes: %s", surface.material.data(), e.what());
						}

						if (!is_used)
						{
							materials.erase(entry);
							refused.insert(surface.material);
							left++;
							continue;
						}
					}

					const std::set<unsigned int> taken(value.triangles.begin(), value.triangles.end());
					for (auto& triangles : groups[i] | std::views::values)
					{
						std::erase_if(triangles, [&](const unsigned int triangle) { return taken.contains(triangle); });
					}

					std::erase_if(groups[i], [](const auto& group) { return group.second.empty(); });
					parts.push_back({i, value.first, entry->second, std::move(value.triangles)});
				}
			}

			ZONETOOL_INFO("reflection probes: %zu surface parts fade in the shader with %zu of %zu materials, %zu parts do not", parts.size(), materials.size(), wanted, left);
			return parts;
		}

		std::vector<probe_mix> select_surface_probes(gfxworld::world_build& build, const probe_lookup& lookup) // BO3 picks a probe per pixel, H1 per surface
		{
			const auto surface_count = build.surfaces.size();
			probe_groups groups(surface_count);
			iw7::parallel_for(static_cast<std::uint32_t>(surface_count), [&](const std::uint32_t i, std::uint32_t)
			{
				if (!build.surfaces[i].is_sky)
				{
					groups[i] = group_triangles(build.surfaces[i], lookup);
				}
			});

			const auto faded = take_faded_parts(build, lookup, groups);
			auto next_faded = faded.begin();
			auto mixes = add_mixes(build, lookup, groups);
			for (auto i = 0u; i < surface_count; i++)
			{
				std::vector<faded_part> parts;
				for (const auto& [probe, triangles] : groups[i])
				{
					parts.emplace_back(i, probe, build.surfaces[i].material, triangles);
				}

				for (; next_faded != faded.end() && next_faded->surface == i; ++next_faded)
				{
					parts.push_back(*next_faded);
				}

				if (parts.empty())
				{
					continue;
				}

				const auto source = build.surfaces[i];
				auto is_first = true;
				for (const auto& [surface, probe, material, triangles] : parts)
				{
					auto part = parts.size() == 1 ? source : gfxworld::copy_triangles(source, triangles);
					part.reflection_probe = probe;
					part.material = material;
					if (is_first)
					{
						build.surfaces[i] = std::move(part);
					}
					else
					{
						build.surfaces.push_back(std::move(part));
					}

					is_first = false;
				}
			}

			ZONETOOL_INFO("reflection probes: %zu surfaces, %zu after the split", surface_count, build.surfaces.size());
			iw7::parallel_for(static_cast<std::uint32_t>(build.models.size()), [&](const std::uint32_t i, std::uint32_t)
			{
				build.models[i].reflection_probe = find_model_probe(build.models[i], lookup);
			});
			return mixes;
		}
	}

	probe_lookup::probe_lookup(const map_source& source, const light_scene& scene)
		: world_(source.gfx_world)
		, scene_(scene)
	{
		std::map<unsigned int, unsigned char> shared;
		const auto add = [&](const unsigned int volume, const unsigned int index)
		{
			const auto& probe = get_probe_array(this->world_, volume).configs[index];
			const auto found = index && probe.config.guid ? shared.find(probe.config.guid) : shared.end();
			if (found != shared.end())
			{
				if (scene.find_volume(to_vector(probe.config.origin)) == volume)
				{
					this->probes_[found->second] = {volume, index, &probe};
				}

				this->index_of_[{volume, index}] = found->second;
				return true;
			}

			if (this->probes_.size() == 255)
			{
				return false;
			}

			const auto new_index = static_cast<unsigned char>(this->probes_.size());
			this->probes_.push_back({volume, index, &probe});
			this->index_of_[{volume, index}] = new_index;
			if (index && probe.config.guid)
			{
				shared.emplace(probe.config.guid, new_index);
			}

			return true;
		};

		const auto main_volume = iw7::map::main_sun_volume(this->world_);
		add(main_volume, 0);
		for (auto volume = 0u; volume < this->world_->sunVolumeCount; volume++)
		{
			if (volume != main_volume)
			{
				add(volume, 0);
			}
		}

		auto left_out = 0u;
		for (auto volume = 0u; volume < this->world_->sunVolumeCount; volume++)
		{
			const auto& array = get_probe_array(this->world_, volume);
			for (auto i = 1u; i <= array.localReflectionProbeCount; i++)
			{
				if (!array.configs[i].exploderDisabled[0] && !get_probe_volumes(array, array.configs[i]).empty() && !add(volume, i))
				{
					left_out++;
				}
			}
		}

		if (left_out)
		{
			ZONETOOL_WARNING("GfxWorld \"%s\": H1 holds 255 reflection probes, %u are left out", source.map.data(), left_out);
		}

		this->sort_by_rank();
	}

	void probe_lookup::sort_by_rank()
	{
		std::vector<unsigned char> order(this->probes_.size());
		std::iota(order.begin(), order.end(), static_cast<unsigned char>(0));
		std::ranges::stable_sort(order.begin() + 1, order.end(), {}, [&](const unsigned char i)
		{
			const auto& source = this->probes_[i];
			return std::tuple(source.index == 0, !source.probe->config.isOverride, get_volume(source.probe->config));
		});

		std::vector<probe_source> sorted;
		std::vector<unsigned char> new_index(order.size());
		for (const auto i : order)
		{
			new_index[i] = static_cast<unsigned char>(sorted.size());
			sorted.push_back(this->probes_[i]);
		}

		this->probes_ = std::move(sorted);
		for (auto& [source, index] : this->index_of_)
		{
			index = new_index[index];
		}
	}

	const std::vector<probe_source>& probe_lookup::probes() const
	{
		return this->probes_;
	}

	std::vector<std::pair<unsigned int, unsigned int>> probe_lookup::sources_of(const unsigned char probe) const
	{
		std::vector<std::pair<unsigned int, unsigned int>> result;
		for (const auto& [source, index] : this->index_of_)
		{
			if (index == probe)
			{
				result.push_back(source);
			}
		}

		return result;
	}

	unsigned char probe_lookup::find(const vector3& position) const
	{
		const auto volume = this->scene_.find_volume(position);
		const auto& array = get_probe_array(this->world_, volume);
		auto best = std::tuple(false, 0.5f, -std::numeric_limits<float>::max()); // override, weight, size
		const auto global = this->index_of_.find({volume, 0});
		auto result = global != this->index_of_.end() ? global->second : static_cast<unsigned char>(0);
		for (auto itr = this->index_of_.lower_bound({volume, 1}); itr != this->index_of_.end() && itr->first.first == volume; ++itr)
		{
			const auto& probe = array.configs[itr->first.second];
			const auto weight = get_probe_weight(array, probe, position);
			const auto rank = std::tuple(probe.config.isOverride, weight, -get_volume(probe.config));
			if (weight >= 0.5f && rank > best)
			{
				best = rank;
				result = itr->second;
			}
		}

		return result;
	}

	bool probe_lookup::reaches(const unsigned char probe, const vector3& position) const
	{
		const auto volume = this->scene_.find_volume(position);
		const auto& array = get_probe_array(this->world_, volume);
		auto is_reached = false;
		for (auto itr = this->index_of_.lower_bound({volume, 0}); itr != this->index_of_.end() && itr->first.first == volume; ++itr)
		{
			const auto& [source, index] = *itr;
			const auto weight = source.second ? get_probe_weight(array, array.configs[source.second], position) : 1.0f;
			if (index == probe)
			{
				is_reached |= weight > 0.0f;
			}
			else if (source.second && weight >= 1.0f && (!probe || index < probe)) // sorted by rank, 0 is the global one
			{
				return false;
			}
		}

		return is_reached;
	}

	std::optional<probe_mix> probe_lookup::find_mix(const vector3& position) const // the first in rank covers the next one
	{
		const auto volume = this->scene_.find_volume(position);
		const auto& array = get_probe_array(this->world_, volume);
		std::map<unsigned char, float> weights;
		for (auto itr = this->index_of_.lower_bound({volume, 1}); itr != this->index_of_.end() && itr->first.first == volume; ++itr)
		{
			const auto& probe = array.configs[itr->first.second];
			if (const auto weight = get_probe_weight(array, probe, position); weight > 0.0f)
			{
				auto& value = weights[itr->second];
				value = std::max(value, weight);
			}
		}

		if (weights.size() < 2)
		{
			return {};
		}

		const auto first = weights.begin();
		const auto second = std::next(first);
		if (this->probes_[first->first].volume != this->probes_[second->first].volume)
		{
			return {};
		}

		const auto rest = (1.0f - first->second) * second->second;
		return probe_mix{first->first, second->first, rest / (first->second + rest), position};
	}

	std::optional<std::vector<fade_plane>> probe_lookup::find_planes(const unsigned char probe, const std::span<const vector3> positions) const
	{
		std::optional<std::vector<fade_plane>> result;
		const auto volume = this->probes_[probe].volume;
		const auto& array = get_probe_array(this->world_, volume);
		for (const auto& [source, index] : this->index_of_)
		{
			if (index != probe || source.first != volume || !source.second)
			{
				continue;
			}

			const auto& config = array.configs[source.second];
			for (auto i = 0u; i < config.numBlends; i++)
			{
				const auto& blend = array.blends[config.firstBlend + i];
				if (std::ranges::none_of(positions, [&](const vector3& position) { return get_blend_weight(blend, position) > 0.0f; }))
				{
					continue;
				}

				if (result || blend.negative || config.exploderFade[0] != 1.0f)
				{
					return {};
				}

				result = get_blend_planes(blend);
				std::erase_if(*result, [&, is_whole = result->size() <= shader_join::probe_fade_rows / 2](const fade_plane& plane)
				{
					return !is_whole && std::ranges::all_of(positions, [&](const vector3& position) { return dot({plane[0], plane[1], plane[2]}, position) + plane[3] >= 0.9999f; });
				});
			}
		}

		return result;
	}

	void reflection_probes::split_fades(gfxworld::world_build& build, const probe_lookup& lookup) // a triangle has one probe
	{
		constexpr auto max_rounds = 6u;
		std::atomic<std::size_t> before{}, after{};
		iw7::parallel_for(static_cast<std::uint32_t>(build.surfaces.size()), [&](const std::uint32_t i, std::uint32_t)
		{
			auto& surface = build.surfaces[i];
			before += surface.indices.size() / 3;
			for (auto round = 0u; round < max_rounds && !surface.is_sky && split_edges(surface, lookup); round++)
			{
			}

			after += surface.indices.size() / 3;
		});
		ZONETOOL_INFO("reflection probes: %zu triangles, %zu after the split at the fades", before.load(), after.load());
	}

	void reflection_probes::build(gfxworld::world_build& build, const light_scene& scene, const probe_lookup& lookup)
	{
		const auto& probes = lookup.probes();
		const auto mixes = select_surface_probes(build, lookup);
		const auto count = probes.size() + mixes.size();
		auto& draw = build.world->draw;
		draw.reflectionProbeCount = static_cast<unsigned int>(count);
		draw.reflectionProbes = build.allocator.allocate_array<target::GfxImage*>(count);
		draw.reflectionProbeOrigins = build.allocator.allocate_array<target::GfxReflectionProbe>(count);
		draw.reflectionProbeTextures = build.allocator.allocate_array<target::GfxRawTexture>(count);
		for (auto i = 0u; i < count; i++)
		{
			draw.reflectionProbes[i] = build.allocator.allocate<target::GfxImage>();
			draw.reflectionProbes[i]->name = build.allocator.duplicate_string(std::format("*reflection_probe{}", i));
			const auto origin = i < probes.size() ? to_vector(probes[i].probe->config.origin) : mixes[i - probes.size()].position;
			std::memcpy(draw.reflectionProbeOrigins[i].origin, &origin, sizeof(origin));
		}

		std::mutex dump_mutex;
		const auto write = [&](const std::uint32_t index, const std::optional<DirectX::ScratchImage>& image)
		{
			if (image)
			{
				std::lock_guard lock(dump_mutex);
				gfximage::dump_chain(draw.reflectionProbes[index]->name, *image, DXGI_FORMAT_R16G16B16A16_FLOAT, target::TS_FUNCTION, target::IMG_CATEGORY_AUTO_GENERATED);
			}
		};
		for (auto volume = 0u; volume < build.source.gfx_world->sunVolumeCount; volume++)
		{
			const auto& array = get_probe_array(build.source.gfx_world, volume);
			const auto data = iw7::probe_lighting::read_stream_buffer(array.pixelData, std::format("sun volume {} probe cubes", volume).data());
			iw7::parallel_for(static_cast<std::uint32_t>(probes.size()), [&](const std::uint32_t index, std::uint32_t)
			{
				if (probes[index].volume != volume)
				{
					return;
				}

				write(index, convert_probe(probes[index], data, array.probeImages, scene));
			});
			iw7::parallel_for(static_cast<std::uint32_t>(mixes.size()), [&](const std::uint32_t index, std::uint32_t)
			{
				const auto& mix = mixes[index];
				if (probes[mix.first].volume != volume)
				{
					return;
				}

				const auto get = [&](const unsigned char probe, const float share)
				{
					return mixed_probe{probes[probe].probe, iw7::probe_lighting::decode_probe_cube(array.probeImages, data.data(), data.size(), probes[probe].index), get_box(probes[probe].probe->config), share};
				};
				write(static_cast<std::uint32_t>(probes.size()) + index, convert_mix({get(mix.first, 1.0f - mix.share), get(mix.second, mix.share)}, mix.position, scene));
			});
		}

		write_probe_volumes(build, lookup);
		ZONETOOL_INFO("reflection probes: %zu cubes", count);
	}
}
