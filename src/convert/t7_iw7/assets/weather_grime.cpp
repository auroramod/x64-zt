#include <std_include.hpp>
#include "../include.hpp"

#include "weather_grime.hpp"

#include "world_material.hpp"
#include "xmodel.hpp"
#include "xmodel_mesh.hpp"

#include "../parallel.hpp"

#include <io/output_cache.hpp>

#include <array>
#include <numbers>

namespace zonetool::t7
{
	namespace converter::iw7::weather_grime
	{
		namespace
		{
			using vec3 = std::array<float, 3>;

			constexpr std::uint16_t no_surface = 0xFFFF;

			std::optional<layer> map_layer;
			std::unordered_map<const Material*, std::vector<placed_surface>> surfaces_of;

			float dot(const vec3& a, const vec3& b)
			{
				return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
			}

			vec3 normalized(const vec3& a)
			{
				const auto length = std::sqrt(dot(a, a));
				return length > 0.0f ? vec3{ a[0] / length, a[1] / length, a[2] / length } : a;
			}

			vec3 unpack_unit(const std::uint32_t packed)
			{
				return normalized({ (packed & 0x3FF) / 1023.0f * 2.0f - 1.0f, ((packed >> 10) & 0x3FF) / 1023.0f * 2.0f - 1.0f,
					((packed >> 20) & 0x3FF) / 1023.0f * 2.0f - 1.0f });
			}

			vec3 direction_of(const float pitch, const float yaw) // sub_141CF0060
			{
				constexpr auto radians = std::numbers::pi_v<float> / 180.0f;
				return normalized({ std::cos(pitch * radians) * std::cos(yaw * radians), std::cos(pitch * radians) * std::sin(yaw * radians),
					std::sin(pitch * radians) });
			}

			void add_direction(std::vector<std::array<float, 4>>& directions, const vec3& direction, const float weight)
			{
				for (auto& known : directions)
				{
					if (dot({ known[0], known[1], known[2] }, direction) > 0.999f)
					{
						known[3] += weight;
						return;
					}
				}
				directions.push_back({ direction[0], direction[1], direction[2], weight });
			}

			struct corner
			{
				float x;
				float y;
				vec3 normal;
				vec3 tangent;
				float handedness;
			};

			void draw_triangle(std::vector<texel_frame>& frames, const window& area, const std::array<corner, 3>& c, const std::uint16_t surface)
			{
				const auto determinant = (c[1].x - c[0].x) * (c[2].y - c[0].y) - (c[2].x - c[0].x) * (c[1].y - c[0].y);
				if (std::fabs(determinant) < 1e-9f)
				{
					return;
				}
				const auto [left, right] = std::minmax({ c[0].x, c[1].x, c[2].x });
				const auto [top, bottom] = std::minmax({ c[0].y, c[1].y, c[2].y });
				const auto x0 = static_cast<int>(std::max(0.0f, std::floor(left - 0.5f)));
				const auto y0 = static_cast<int>(std::max(0.0f, std::floor(top - 0.5f)));
				const auto x1 = static_cast<int>(std::min<float>(static_cast<float>(area.width) - 1.0f, std::ceil(right)));
				const auto y1 = static_cast<int>(std::min<float>(static_cast<float>(area.height) - 1.0f, std::ceil(bottom)));
				const auto pack = [](const float value)
				{
					return static_cast<std::int16_t>(std::clamp(value, -1.0f, 1.0f) * 32767.0f);
				};
				for (auto y = y0; y <= y1; y++)
				{
					for (auto x = x0; x <= x1; x++)
					{
						const auto px = static_cast<float>(x) + 0.5f - c[0].x;
						const auto py = static_cast<float>(y) + 0.5f - c[0].y;
						const auto b1 = (px * (c[2].y - c[0].y) - (c[2].x - c[0].x) * py) / determinant;
						const auto b2 = ((c[1].x - c[0].x) * py - px * (c[1].y - c[0].y)) / determinant;
						const auto b0 = 1.0f - b1 - b2;
						if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f)
						{
							continue;
						}
						auto& frame = frames[static_cast<std::size_t>(y) * area.width + x];
						if (frame.surface != no_surface)
						{
							continue;
						}
						for (auto k = 0; k < 3; k++)
						{
							frame.normal[k] = pack(c[0].normal[k] * b0 + c[1].normal[k] * b1 + c[2].normal[k] * b2);
							frame.tangent[k] = pack(c[0].tangent[k] * b0 + c[1].tangent[k] * b1 + c[2].tangent[k] * b2);
						}
						frame.handedness = c[0].handedness < 0.0f ? -1 : 1;
						frame.surface = surface;
					}
				}
			}

			void draw_surface(std::vector<texel_frame>& frames, const window& area, const placed_surface& surface, const std::uint16_t id)
			{
				constexpr float origin[3] = {};
				constexpr float axis[3][3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
				const auto triangles = static_cast<unsigned int>(surface.mesh->surfs[surface.index].triCount);
				for (auto first = 0u; first < triangles; first += 4096)
				{
					std::vector<zonetool::iw7::GfxWorldVertex> verts;
					std::vector<unsigned short> indices;
					if (!xmodel_mesh::append_placed_world(surface.mesh, surface.index, first, std::min(4096u, triangles - first), origin, axis,
						1.0f, verts, indices, 0xFFFF))
					{
						continue;
					}
					for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
					{
						std::array<corner, 3> corners{};
						float centre[2] = {};
						for (auto k = 0u; k < 3; k++)
						{
							const auto& v = verts[indices[i + k]];
							corners[k] = { (v.texCoord[0] - area.origin[0]) / area.span[0], (v.texCoord[1] - area.origin[1]) / area.span[1],
								unpack_unit(v.normal.packed), unpack_unit(v.tangent.packed), v.binormalSign };
							centre[0] += corners[k].x / 3.0f;
							centre[1] += corners[k].y / 3.0f;
						}
						const auto shift_x = area.repeats ? std::floor(centre[0]) : 0.0f;
						const auto shift_y = area.repeats ? std::floor(centre[1]) : 0.0f;
						const auto reach = area.repeats ? 1 : 0;
						for (auto dy = -reach; dy <= reach; dy++)
						{
							for (auto dx = -reach; dx <= reach; dx++)
							{
								auto moved = corners;
								for (auto& c : moved)
								{
									c.x = (c.x - shift_x + static_cast<float>(dx)) * static_cast<float>(area.width);
									c.y = (c.y - shift_y + static_cast<float>(dy)) * static_cast<float>(area.height);
								}
								draw_triangle(frames, area, moved, id);
							}
						}
					}
				}
			}
		}

		void prepare(const GfxWorld* world)
		{
			map_layer.reset();
			surfaces_of.clear();

			const GfxWeatherGrimeVolume* volume = nullptr;
			for (auto i = 0u; i < world->weatherGrimeVolumeCount && !volume; i++)
			{
				if (world->weatherGrimeVolumes[i].enabled)
				{
					volume = &world->weatherGrimeVolumes[i];
				}
			}
			if (!volume || !volume->weatherColorMap || !volume->weatherNormalMap || !volume->weatherGlossMap)
			{
				return;
			}
			map_layer = { volume->weatherGlossMap, volume->weatherColorMap, volume->weatherNormalMap,
				direction_of(volume->weatherPitch, volume->weatherYaw),
				{ volume->weatherTint[0], volume->weatherTint[1], volume->weatherTint[2] }, volume->weatherTiling };

			std::map<std::tuple<const Material*, XModelMesh*, unsigned int>, std::size_t> known;
			for (auto i = 0u; i < world->dpvs.smodelCount; i++)
			{
				const auto& inst = world->dpvs.smodelDrawInsts[i];
				if (!inst.model)
				{
					continue;
				}
				const auto& axis = inst.placement.axis;
				const auto& d = map_layer->direction;
				const auto local = normalized({ dot(d, { axis[0][0], axis[0][1], axis[0][2] }), dot(d, { axis[1][0], axis[1][1], axis[1][2] }),
					dot(d, { axis[2][0], axis[2][1], axis[2][2] }) });
				const auto weight = inst.placement.scale * inst.placement.scale;

				auto lod = 0u;
				for (const auto& [mesh, materials] : xmodel::lod_meshes(inst.model))
				{
					for (auto s = 0u; s < materials.size(); s++)
					{
						if (!materials[s])
						{
							continue;
						}
						auto& surfaces = surfaces_of[materials[s]];
						const auto [entry, added] = known.try_emplace({ materials[s], mesh, s }, surfaces.size());
						if (added)
						{
							surfaces.push_back({ mesh, s, lod });
						}
						add_direction(surfaces[entry->second].directions, local, weight);
					}
					lod++;
				}
			}
			for (auto& [material, surfaces] : surfaces_of)
			{
				std::ranges::stable_sort(surfaces, {}, &placed_surface::lod);
			}
			ZONETOOL_INFO("weather grime: %s, tiling %.1f, tint %.3f %.3f %.3f, direction %.2f %.2f %.2f", map_layer->color_map->name, map_layer->tiling, map_layer->tint[0],
				map_layer->tint[1], map_layer->tint[2], map_layer->direction[0], map_layer->direction[1], map_layer->direction[2]);
		}

		const layer* find(const Material* material)
		{
			return map_layer && surfaces_of.contains(material) ? &*map_layer : nullptr;
		}

		std::uint64_t fingerprint_of(const Material* material)
		{
			fingerprint fp;
			fp.add(map_layer->color_map->name).add(map_layer->normal_map->name).add(map_layer->gloss_map->name).add_value(map_layer->tiling);
			for (auto k = 0; k < 3; k++)
			{
				fp.add_value(map_layer->tint[k]).add_value(map_layer->direction[k]);
			}
			for (const auto& surface : surfaces_of.at(material))
			{
				fp.add(surface.mesh->name).add_value(surface.index);
				for (const auto& direction : surface.directions)
				{
					for (const auto value : direction)
					{
						fp.add_value(value);
					}
				}
			}
			return fp.value();
		}

		std::vector<std::vector<float>> coverage_levels(const Material* material, const window& area, const falloff& edge,
			const std::vector<std::array<float, 3>>& normals, const std::uint32_t levels)
		{
			const auto& surfaces = surfaces_of.at(material);
			std::vector<texel_frame> frames(static_cast<std::size_t>(area.width) * area.height, { {}, {}, 0, no_surface });
			for (auto i = 0u; i < surfaces.size() && i < no_surface; i++)
			{
				draw_surface(frames, area, surfaces[i], static_cast<std::uint16_t>(i));
			}

			std::vector<std::vector<float>> values(levels), weights(levels);
			values[0].resize(frames.size());
			weights[0].resize(frames.size());
			parallel_for(area.height, [&](const std::uint32_t y, std::uint32_t)
			{
				for (auto x = 0u; x < area.width; x++)
				{
					const auto i = static_cast<std::size_t>(y) * area.width + x;
					const auto& frame = frames[i];
					if (frame.surface == no_surface)
					{
						continue;
					}
					const auto n = normalized({ static_cast<float>(frame.normal[0]), static_cast<float>(frame.normal[1]),
						static_cast<float>(frame.normal[2]) });
					const auto t = normalized({ static_cast<float>(frame.tangent[0]), static_cast<float>(frame.tangent[1]),
						static_cast<float>(frame.tangent[2]) });
					const auto sign = static_cast<float>(frame.handedness);
					const vec3 b = { (n[1] * t[2] - n[2] * t[1]) * sign, (n[2] * t[0] - n[0] * t[2]) * sign, (n[0] * t[1] - n[1] * t[0]) * sign };
					const auto& m = normals[i];
					const auto bent = normalized({ t[0] * m[0] + b[0] * m[1] + n[0] * m[2], t[1] * m[0] + b[1] * m[1] + n[1] * m[2],
						t[2] * m[0] + b[2] * m[1] + n[2] * m[2] });

					auto sum = 0.0f;
					auto total = 0.0f;
					for (const auto& direction : surfaces[frame.surface].directions)
					{
						const auto facing = std::clamp(dot(bent, { direction[0], direction[1], direction[2] }), 0.0f, 1.0f);
						const auto covered = facing > 0.0f ? (std::pow(facing, edge.harshness) - edge.threshold) / std::max(1.0f - edge.threshold, 0.0001f) : 0.0f;
						sum += std::clamp(covered, 0.0f, 1.0f) * direction[3];
						total += direction[3];
					}
					values[0][i] = total > 0.0f ? sum / total : 0.0f;
					weights[0][i] = 1.0f;
				}
			});

			const auto size_at = [](const std::uint32_t size, const std::uint32_t level)
			{
				return std::max(1u, size >> level);
			};
			for (auto level = 1u; level < levels; level++)
			{
				const auto w = size_at(area.width, level), h = size_at(area.height, level);
				const auto pw = size_at(area.width, level - 1), ph = size_at(area.height, level - 1);
				values[level].resize(static_cast<std::size_t>(w) * h);
				weights[level].resize(static_cast<std::size_t>(w) * h);
				for (auto y = 0u; y < h; y++)
				{
					for (auto x = 0u; x < w; x++)
					{
						auto sum = 0.0f;
						auto total = 0.0f;
						for (auto k = 0u; k < 4; k++)
						{
							const auto from = static_cast<std::size_t>(std::min(y * 2 + (k >> 1), ph - 1)) * pw + std::min(x * 2 + (k & 1), pw - 1);
							sum += values[level - 1][from] * weights[level - 1][from];
							total += weights[level - 1][from];
						}
						const auto i = static_cast<std::size_t>(y) * w + x;
						values[level][i] = total > 0.0f ? sum / total : 0.0f;
						weights[level][i] = total * 0.25f;
					}
				}
			}

			const auto covered = weights.back()[0];
			const auto mean = values.back()[0];
			for (auto level = static_cast<int>(levels) - 2; level >= 0; level--)
			{
				const auto w = size_at(area.width, level), h = size_at(area.height, level);
				const auto cw = size_at(area.width, level + 1), ch = size_at(area.height, level + 1);
				for (auto y = 0u; y < h; y++)
				{
					for (auto x = 0u; x < w; x++)
					{
						const auto i = static_cast<std::size_t>(y) * w + x;
						if (weights[level][i] <= 0.0f)
						{
							values[level][i] = values[level + 1][static_cast<std::size_t>(std::min(y / 2, ch - 1)) * cw + std::min(x / 2, cw - 1)];
						}
					}
				}
			}
			ZONETOOL_INFO("material %s: BO3 weather layer %.0f%% opaque over %zu placed surfaces (%.0f%% of its texels are drawn)", material->name,
				mean * 100.0f, surfaces.size(), covered * 100.0f);
			return values;
		}
	}
}
