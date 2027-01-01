#include <std_include.hpp>
#include "lightmaps.hpp"
#include "surface_lights.hpp"
#include "../comworld.hpp"

#include <iw7_h1/assets/gfximage.hpp>
#include <t7_iw7/parallel.hpp>

namespace zonetool::t7::converter::h1::world_light::lightmaps
{
	namespace
	{
		namespace gfximage = zonetool::iw7::converter::h1::gfximage;

		constexpr auto sun_resolution = 4u;
		constexpr auto fit_count = 17u;

		vector3 get_side(const vector3& normal)
		{
			return normalize(cross(std::abs(normal.z) < 0.9f ? vector3{0.0f, 0.0f, 1.0f} : vector3{1.0f, 0.0f, 0.0f}, normal));
		}

		std::array<vector3, fit_count> get_fit_normals(const vector3& normal)
		{
			const auto u = get_side(normal);
			const auto v = cross(normal, u);
			std::array<vector3, fit_count> result{normal};
			for (auto i = 0u; i < fit_count - 1; i++)
			{
				const auto outer = i >= 8;
				const auto slope = outer ? std::numbers::pi_v<float> / 3.0f : std::numbers::pi_v<float> / 6.0f;
				const auto turn = (static_cast<float>(i % 8) + (outer ? 0.5f : 0.0f)) * std::numbers::pi_v<float> / 4.0f;
				result[i + 1] = normal * std::cos(slope) + (u * std::cos(turn) + v * std::sin(turn)) * std::sin(slope);
			}

			return result;
		}

		struct fit_result
		{
			vector3 ambient;
			vector3 directional;
			float error;
		};

		fit_result fit_terms(const vector3& direction, const std::array<vector3, fit_count>& normals, const std::array<vector3, fit_count>& light)
		{
			std::array<float, fit_count> terms;
			auto term_sum = 0.0f, square_sum = 0.0f, largest = 0.0f;
			vector3 light_sum{};
			vector3 product_sum{};
			for (auto i = 0u; i < fit_count; i++)
			{
				terms[i] = std::clamp(dot(normals[i], direction), 0.0f, 1.0f);
				largest = std::max(largest, terms[i]);
				term_sum += terms[i];
				square_sum += terms[i] * terms[i];
				light_sum = light_sum + light[i];
				product_sum = product_sum + light[i] * terms[i];
			}

			fit_result result{};
			const auto determinant = fit_count * square_sum - term_sum * term_sum;
			for (auto axis = 0u; axis < 3; axis++)
			{
				const auto sum = get_axis(light_sum, axis);
				const auto product = get_axis(product_sum, axis);
				auto directional = determinant > 1e-6f ? (fit_count * product - term_sum * sum) / determinant : 0.0f;
				directional = std::min(directional, product / square_sum);
				auto ambient = std::max((sum - directional * term_sum) / fit_count, 0.0f);
				if (ambient + directional < 0.0f) // light is never negative
				{
					directional = -ambient;
				}

				get_axis(result.directional, axis) = directional;
				get_axis(result.ambient, axis) = ambient;
			}

			for (auto i = 0u; i < fit_count; i++)
			{
				const auto difference = result.ambient + result.directional * terms[i] - light[i];
				result.error += dot(difference, difference);
			}

			return result;
		}

		std::array<vector3, 3> get_slopes(const vector3& normal, const std::array<vector3, fit_count>& normals, const std::array<vector3, fit_count>& light) // of each color
		{
			const auto u = get_side(normal);
			const auto v = cross(normal, u);
			auto mean_depth = 0.0f;
			vector3 mean_light{};
			for (auto i = 0u; i < fit_count; i++)
			{
				mean_depth += dot(normals[i], normal) / fit_count;
				mean_light = mean_light + light[i] * (1.0f / fit_count);
			}

			std::array<vector3, 3> slopes{};
			vector3 scale{};
			for (auto i = 0u; i < fit_count; i++) // the rings make the three axes independent
			{
				const vector3 offset{dot(normals[i], u), dot(normals[i], v), dot(normals[i], normal) - mean_depth};
				scale = scale + offset * offset;
				const auto difference = light[i] - mean_light;
				for (auto axis = 0u; axis < 3; axis++)
				{
					slopes[axis] = slopes[axis] + offset * get_axis(difference, axis);
				}
			}

			for (auto& slope : slopes)
			{
				slope = u * (slope.x / scale.x) + v * (slope.y / scale.y) + normal * (slope.z / scale.z);
			}

			return slopes;
		}

		vector3 find_main_axis(const std::array<vector3, 3>& slopes)
		{
			auto axis = *std::ranges::max_element(slopes, {}, [](const vector3& slope) { return length(slope); });
			for (auto step = 0; step < 8; step++)
			{
				axis = length(axis) > 1e-12f ? normalize(axis) : axis;
				vector3 next{};
				for (const auto& slope : slopes)
				{
					next = next + slope * dot(slope, axis);
				}

				axis = next;
			}

			return axis;
		}

		bool is_covered(const light_scene& scene, const vector3& position, const vector3& normal) // by another wall
		{
			constexpr auto reach = 24.0f;
			return scene.is_blocked(position + normal * 0.5f, position + normal * reach);
		}

		baked_light fit_light(const surface_point& point, const std::vector<vector3>& positions, const std::vector<std::uint16_t>& lights, const light_scene& scene, const target::ComWorld* world)
		{
			const auto normals = get_fit_normals(point.normal);
			std::array<vector3, fit_count> light{};
			for (const auto& position : positions)
			{
				std::array<vector3, fit_count> here{};
				scene.diffuse(position, normals, here);
				for (const auto index : lights)
				{
					surface_lights::add_light(world, index, scene, position, point.normal, normals, here);
				}

				for (auto i = 0u; i < fit_count; i++)
				{
					light[i] = light[i] + here[i] * (1.0f / static_cast<float>(positions.size()));
				}
			}

			auto direction = point.normal;
			auto best = fit_terms(direction, normals, light);
			const auto try_axis = [&](const vector3& axis, const float margin) // neighbors blend, so they keep one direction when others are hardly better
			{
				if (length(axis) <= 1e-12f)
				{
					return;
				}

				const auto unit = normalize(axis);
				const auto limit = best.error * margin;
				for (const auto lean : {0.0f, 0.5f, 1.0f})
				{
					const auto candidate = normalize(unit + point.normal * (std::max(-dot(unit, point.normal), 0.0f) + lean)); // the image holds x and y
					const auto fit = fit_terms(candidate, normals, light);
					if (fit.error < std::min(best.error, limit))
					{
						best = fit;
						direction = candidate;
					}
				}
			};

			const auto slopes = get_slopes(point.normal, normals, light);
			const auto brighter = slopes[0] * 0.299f + slopes[1] * 0.587f + slopes[2] * 0.114f;
			auto axis = find_main_axis(slopes);
			const auto share = dot(axis, brighter);
			const auto is_clear = std::abs(share) > 0.2f * length(axis) * (length(slopes[0]) + length(slopes[1]) + length(slopes[2])) / 3.0f;
			axis = axis * ((is_clear ? share : axis.z) < 0.0f ? -1.0f : 1.0f);
			try_axis(axis, 1.0f);
			try_axis(axis * -1.0f, 0.7f);
			try_axis(brighter, 0.7f);
			return {best.ambient, best.directional, {dot(direction, point.tangent), dot(direction, point.binormal), dot(direction, point.normal)}};
		}

		surface_point get_point(const lightmap_atlas& atlas, const std::vector<gfxworld::world_surface>& surfaces, const chart_sample& sample)
		{
			const auto& triangle = atlas.get_triangle(sample.triangle);
			const auto& surface = surfaces[triangle.surface];
			surface_point result{};
			auto sign = 1.0f;
			for (auto corner = 0u; corner < 3; corner++)
			{
				const auto& vertex = surface.vertices[surface.indices[triangle.first_index + corner]];
				result.position = result.position + to_vector(vertex.xyz) * sample.weights[corner];
				result.normal = result.normal + unpack_direction(vertex.normal.packed) * sample.weights[corner];
				result.tangent = result.tangent + unpack_direction(vertex.tangent.packed) * sample.weights[corner];
				sign = std::copysign(1.0f, vertex.binormalSign);
			}

			result.normal = length(result.normal) > 0.1f ? normalize(result.normal) : triangle.normal;
			result.tangent = normalize(result.tangent - result.normal * dot(result.tangent, result.normal));
			result.binormal = cross(result.normal, result.tangent) * sign;
			return result;
		}

		std::vector<std::vector<vector3>> find_places(const lightmap_atlas& atlas, const std::vector<gfxworld::world_surface>& surfaces, const lightmap_chart& chart,
			const std::vector<chart_sample>& samples, const light_scene& scene) // whose light each texel gets
		{
			struct place
			{
				vector3 position;
				bool is_covered;
			};

			const auto make_place = [&](const chart_sample& sample)
			{
				const auto point = get_point(atlas, surfaces, sample);
				return place{point.position, is_covered(scene, point.position, atlas.get_triangle(sample.triangle).normal)};
			};

			std::vector<place> places;
			std::ranges::transform(chart.is_single_texel() ? atlas.spread(chart, 12) : samples, std::back_inserter(places), make_place);
			const auto gather = [&](auto&& is_used)
			{
				std::vector<vector3> result;
				for (std::size_t i = 0; i < places.size(); i++)
				{
					if (!places[i].is_covered && is_used(i))
					{
						result.push_back(places[i].position);
					}
				}

				return result;
			};

			std::vector<std::vector<vector3>> result;
			std::map<std::pair<unsigned int, unsigned int>, std::size_t> texels;
			const auto has_covered = !chart.is_single_texel() && std::ranges::any_of(places, &place::is_covered);
			for (std::size_t i = 0; i < samples.size() && has_covered; i++)
			{
				texels.emplace(std::pair(samples[i].x, samples[i].y), i);
			}

			for (std::size_t i = 0; i < samples.size(); i++)
			{
				std::vector<vector3> used;
				if (chart.is_single_texel())
				{
					used = gather([](std::size_t) { return true; });
				}
				else if (places[i].is_covered)
				{
					for (auto y = -1; y <= 1; y++)
					{
						for (auto x = -1; x <= 1; x++)
						{
							const auto found = texels.find({samples[i].x + x, samples[i].y + y});
							if (found != texels.end() && !places[found->second].is_covered)
							{
								used.push_back(places[found->second].position);
							}
						}
					}
				}

				result.push_back(used.empty() ? std::vector{places[std::min(i, places.size() - 1)].position} : std::move(used));
			}

			return result;
		}

		std::optional<DirectX::ScratchImage> make_image(const DXGI_FORMAT format, const unsigned int width, const unsigned int height)
		{
			DirectX::ScratchImage image;
			if (FAILED(image.Initialize2D(format, width, height, 1, 1)))
			{
				return {};
			}

			std::memset(image.GetPixels(), 0, image.GetPixelsSize());
			return image;
		}

		std::optional<std::string> dump_secondary(const lightmap_atlas& atlas, const std::vector<gfxworld::world_surface>& surfaces, const light_scene& scene, const target::ComWorld* world,
			const unsigned int page)
		{
			auto image = make_image(DXGI_FORMAT_R32G32B32A32_FLOAT, atlas.width, atlas.get_height() * 2);
			if (!image)
			{
				return {};
			}

			auto* pixels = reinterpret_cast<float*>(image->GetPixels());
			const auto write = [&](const unsigned int x, const unsigned int y, const vector3& color, const float direction)
			{
				auto* pixel = pixels + (static_cast<std::size_t>(y) * atlas.width + x) * 4;
				pixel[0] = color.x;
				pixel[1] = color.y;
				pixel[2] = color.z;
				pixel[3] = direction;
			};

			std::atomic<std::uint64_t> texel_count{};
			iw7::parallel_for(static_cast<std::uint32_t>(atlas.get_charts().size()), [&](const std::uint32_t index, std::uint32_t)
			{
				const auto& chart = atlas.get_charts()[index];
				if (chart.page != page)
				{
					return;
				}

				const auto samples = atlas.rasterize(chart, 1);
				const auto places = find_places(atlas, surfaces, chart, samples, scene);
				for (std::size_t i = 0; i < samples.size(); i++)
				{
					const auto& sample = samples[i];
					const auto light = fit_light(get_point(atlas, surfaces, sample), places[i], surfaces[atlas.get_triangle(sample.triangle).surface].baked_lights, scene, world);
					write(sample.x, sample.y, light.ambient, light.direction.x);
					write(sample.x, sample.y + atlas.get_height(), light.directional, light.direction.y);
				}

				texel_count += samples.size();
			});

			ZONETOOL_INFO("lightmap %u: %llu texels with light", page, texel_count.load());
			return gfximage::dump_chain(std::format("*lightmap{}_secondary", page), *image, DXGI_FORMAT_R16G16B16A16_FLOAT, target::TS_FUNCTION, target::IMG_CATEGORY_LIGHTMAP);
		}

		std::optional<std::string> dump_primary(const lightmap_atlas& atlas, const std::vector<gfxworld::world_surface>& surfaces, const light_scene& scene,
			const target::ComWorld* world, const unsigned int page)
		{
			const auto width = atlas.width * sun_resolution;
			auto image = make_image(DXGI_FORMAT_R8G8_UNORM, width, atlas.get_height() * sun_resolution);
			if (!image)
			{
				return {};
			}

			const auto write = [&](const auto& sample, const float sun, const float cloud)
			{
				auto* pixel = image->GetPixels() + (static_cast<std::size_t>(sample.y) * width + sample.x) * 2;
				pixel[0] = static_cast<std::uint8_t>(sun * 255.0f + 0.5f);
				pixel[1] = static_cast<std::uint8_t>(cloud * 255.0f + 0.5f);
			};

			iw7::parallel_for(static_cast<std::uint32_t>(atlas.get_charts().size()), [&](const std::uint32_t index, std::uint32_t)
			{
				const auto& chart = atlas.get_charts()[index];
				if (chart.page != page)
				{
					return;
				}

				const auto measure = [&](const chart_sample& sample) // light, clouds
				{
					const auto& triangle = atlas.get_triangle(sample.triangle);
					const auto position = triangle.corners[0] * sample.weights[0] + triangle.corners[1] * sample.weights[1]
						+ triangle.corners[2] * sample.weights[2];
					const auto& surface = surfaces[triangle.surface];
					if (!surface.sees_sun)
					{
						return std::pair(surface_lights::get_visibility(surface.lights, scene, world, position, triangle.normal, surface.transmits_light), 1.0f);
					}

					const auto faces_sun = dot(triangle.normal, scene.sun_direction()) > 0.0f;
					const auto round_ray = faces_sun ? std::nullopt : surface_lights::find_round_ray(triangle.corners, triangle.shading_normals, triangle.normal, sample.weights, scene.sun_direction());
					const auto is_lit = scene.has_sun() && ((faces_sun && scene.sees_sun(position, triangle.normal))
						|| (round_ray && scene.sees_sun(round_ray->start, round_ray->normal))
						|| (!faces_sun && surface.transmits_light && scene.sees_sun(position, triangle.normal * -1.0f)));
					const auto cloud = std::min(scene.get_cloud_level(position), 1.0f);
					return std::pair(is_lit ? cloud : 0.0f, cloud);
				};

				auto samples = atlas.rasterize(chart, sun_resolution);
				if (!chart.is_single_texel())
				{
					for (const auto& sample : samples)
					{
						const auto [sun, cloud] = measure(sample);
						write(sample, sun, cloud);
					}

					return;
				}

				const auto texels = samples;
				const auto covered = std::ranges::stable_partition(samples, [&](const chart_sample& sample)
				{
					return !is_covered(scene, get_point(atlas, surfaces, sample).position, atlas.get_triangle(sample.triangle).normal);
				});
				samples.resize(covered.begin() == samples.begin() ? samples.size() : covered.begin() - samples.begin());
				auto sun_sum = 0.0f, cloud_sum = 0.0f;
				for (const auto& sample : samples)
				{
					const auto [sun, cloud] = measure(sample);
					sun_sum += sun;
					cloud_sum += cloud;
				}

				const auto count = static_cast<float>(samples.size());
				std::ranges::for_each(texels, [&](const chart_sample& texel) { write(texel, sun_sum / count, cloud_sum / count); });
			});

			return gfximage::dump_chain(std::format("*lightmap{}_primary", page), *image, scene.has_clouds() ? DXGI_FORMAT_BC5_UNORM : DXGI_FORMAT_BC4_UNORM, target::TS_FUNCTION, target::IMG_CATEGORY_LIGHTMAP);
		}
	}

	void bake(gfxworld::world_build& build, const light_scene& scene)
	{
		const lightmap_atlas atlas(build.surfaces, scene);
		if (atlas.get_charts().empty())
		{
			return;
		}

		std::vector<gfxworld::lightmap> lightmaps;
		for (auto page = 0u; page < atlas.get_page_count(); page++)
		{
			const auto primary = dump_primary(atlas, build.surfaces, scene, comworld::get(build.source), page);
			const auto secondary = dump_secondary(atlas, build.surfaces, scene, comworld::get(build.source), page);
			if (!primary || !secondary)
			{
				ZONETOOL_WARNING("GfxWorld \"%s\" has no lightmap", build.source.map.data());
				return;
			}

			lightmaps.push_back({*primary, *secondary});
		}

		const auto surface_count = build.surfaces.size();
		atlas.write_coordinates(build.surfaces);
		build.lightmaps = std::move(lightmaps);
		ZONETOOL_INFO("lightmap: %zu surfaces, %zu after the split", surface_count, build.surfaces.size());
	}
}
