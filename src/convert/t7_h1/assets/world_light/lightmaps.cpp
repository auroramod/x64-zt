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

		baked_light fit_light(const surface_point& point, const std::vector<std::uint16_t>& lights, const light_scene& scene, const target::ComWorld* world)
		{
			const auto normals = get_fit_normals(point.normal);
			std::array<vector3, fit_count> light{};
			scene.diffuse(point.position, normals, light);
			for (const auto index : lights)
			{
				surface_lights::add_light(world, index, scene, point.position, point.normal, normals, light);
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
				for (const auto& sample : samples)
				{
					const auto light = fit_light(get_point(atlas, surfaces, sample), surfaces[atlas.get_triangle(sample.triangle).surface].baked_lights, scene, world);
					write(sample.x, sample.y, light.ambient, light.direction.x);
					write(sample.x, sample.y + atlas.get_height(), light.directional, light.direction.y);
				}

				texel_count += samples.size();
			});

			ZONETOOL_INFO("lightmap %u: %llu texels with light", page, texel_count.load());
			return gfximage::dump_chain(std::format("*lightmap{}_secondary", page), *image, DXGI_FORMAT_R16G16B16A16_FLOAT, target::TS_FUNCTION, target::IMG_CATEGORY_LIGHTMAP);
		}

		struct sun_ray
		{
			vector3 start;
			vector3 normal;
		};

		std::optional<sun_ray> find_round_ray(const lightmap_triangle& triangle, const chart_sample& sample, const vector3& position, const vector3& sun) // of a flat face that turns away from the sun
		{
			constexpr auto max_lift = 4.0f;
			vector3 normal{};
			vector3 lift{};
			for (auto corner = 0u; corner < 3; corner++)
			{
				const auto& vertex_normal = triangle.shading_normals[corner];
				normal = normal + vertex_normal * sample.weights[corner];
				lift = lift - vertex_normal * (std::min(dot(position - triangle.corners[corner], vertex_normal), 0.0f) * sample.weights[corner]);
			}

			normal = normalize(normal);
			if (dot(normal, triangle.normal) <= 0.5f || dot(normal, sun) <= 0.0f)
			{
				return {};
			}

			const auto height = length(lift);
			return sun_ray{position + lift * (height > max_lift ? max_lift / height : 1.0f), normal};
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

				for (const auto& sample : atlas.rasterize(chart, sun_resolution))
				{
					const auto& triangle = atlas.get_triangle(sample.triangle);
					const auto position = triangle.corners[0] * sample.weights[0] + triangle.corners[1] * sample.weights[1]
						+ triangle.corners[2] * sample.weights[2];
					const auto& surface = surfaces[triangle.surface];
					if (!surface.sees_sun)
					{
						const auto visible = surface_lights::get_visibility(surface.lights, scene, world, position, triangle.normal, surface.transmits_light);
						write(sample, visible, 1.0f);
						continue;
					}

					const auto faces_sun = dot(triangle.normal, scene.sun_direction()) > 0.0f;
					const auto round_ray = faces_sun ? std::nullopt : find_round_ray(triangle, sample, position, scene.sun_direction());
					const auto is_lit = scene.has_sun() && ((faces_sun && scene.sees_sun(position, triangle.normal))
						|| (round_ray && scene.sees_sun(round_ray->start, round_ray->normal))
						|| (!faces_sun && surface.transmits_light && scene.sees_sun(position, triangle.normal * -1.0f)));
					const auto cloud = std::min(scene.get_cloud_level(position), 1.0f);
					write(sample, is_lit ? cloud : 0.0f, cloud);
				}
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
