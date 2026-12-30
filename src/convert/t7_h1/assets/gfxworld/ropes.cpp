#include <std_include.hpp>
#include "ropes.hpp"
#include "model_surfaces.hpp"
#include "../material.hpp"

namespace zonetool::t7::converter::h1::gfxworld
{
	namespace
	{
		using vector = std::array<float, 3>;

		vector cross(const vector& a, const vector& b)
		{
			return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		}

		vector normalize(const vector& value)
		{
			const auto length = std::hypot(value[0], value[1], value[2]);
			return length > 0.0f ? vector{value[0] / length, value[1] / length, value[2] / length} : vector{0.0f, 0.0f, 1.0f};
		}

		double find_curve(const double width, const double height, const double length) // a of z = a * cosh(x / a)
		{
			const auto target = std::sqrt(length * length - height * height) / width; // sinh(t) / t with t = width / 2a
			auto low = 0.0;
			auto high = 50.0;
			for (auto i = 0; i < 100; i++)
			{
				const auto middle = (low + high) * 0.5;
				(std::sinh(middle) / middle < target ? low : high) = middle;
			}

			return width / (low + high);
		}

		std::vector<vector> hang(const float* start, const float* end, const double length)
		{
			constexpr auto segments = 24;
			const auto width = std::hypot(static_cast<double>(end[0]) - start[0], static_cast<double>(end[1]) - start[1]);
			const auto height = static_cast<double>(end[2]) - start[2];
			const auto sags = width > 1.0 && length > std::hypot(width, height) * 1.0001;
			const auto curve = sags ? find_curve(width, height, length) : 0.0;
			const auto lowest = sags ? width * 0.5 - curve * std::atanh(height / length) : 0.0;
			std::vector<vector> result;
			for (auto i = 0; i <= segments; i++)
			{
				const auto share = static_cast<double>(i) / segments;
				const auto z = sags ? curve * (std::cosh((width * share - lowest) / curve) - std::cosh(lowest / curve)) : height * share;
				result.push_back({static_cast<float>(start[0] + (end[0] - start[0]) * share), static_cast<float>(start[1] + (end[1] - start[1]) * share), static_cast<float>(start[2] + z)});
			}

			return result;
		}

		void add_tube(world_surface& surface, const std::vector<vector>& points, const float radius, const int slices)
		{
			const auto turn = 2.0f * std::numbers::pi_v<float> * radius;
			auto walked = 0.0f;
			for (std::size_t i = 0; i < points.size(); i++)
			{
				const auto& before = points[i ? i - 1 : 0];
				const auto& after = points[std::min(i + 1, points.size() - 1)];
				const auto forward = normalize({after[0] - before[0], after[1] - before[1], after[2] - before[2]});
				const auto side = normalize(cross(forward, std::abs(forward[2]) > 0.99f ? vector{1.0f, 0.0f, 0.0f} : vector{0.0f, 0.0f, 1.0f}));
				const auto up = cross(side, forward);
				walked += i ? std::hypot(points[i][0] - before[0], points[i][1] - before[1], points[i][2] - before[2]) : 0.0f;
				for (auto slice = 0; slice <= slices; slice++)
				{
					const auto share = static_cast<float>(slice) / static_cast<float>(slices);
					const auto angle = share * 2.0f * std::numbers::pi_v<float>;
					vector normal, tangent, position;
					for (auto axis = 0; axis < 3; axis++)
					{
						normal[axis] = side[axis] * std::cos(angle) + up[axis] * std::sin(angle);
						tangent[axis] = up[axis] * std::cos(angle) - side[axis] * std::sin(angle);
						position[axis] = points[i][axis] + normal[axis] * radius;
					}

					const float uv[]{share, walked / turn};
					surface.vertices.emplace_back(make_vertex(position.data(), uv, normal.data(), tangent.data(), -1.0f));
				}
			}

			const auto row = slices + 1;
			for (auto i = 0; i + 1 < static_cast<int>(points.size()); i++)
			{
				for (auto slice = 0; slice < slices; slice++)
				{
					const auto corner = i * row + slice;
					for (const auto index : {corner, corner + 1, corner + row, corner + 1, corner + row + 1, corner + row})
					{
						surface.indices.emplace_back(static_cast<unsigned short>(index));
					}
				}
			}
		}
	}

	void add_ropes(world_build& build)
	{
		constexpr auto rest_length = 0.9f; // 0x14146BC5E
		const auto* clip_map = build.source.clip_map;
		for (const auto& rope : std::span(clip_map ? clip_map->constraints : nullptr, clip_map ? clip_map->num_constraints : 0))
		{
			if (rope.type != CONSTRAINT_ROPE)
			{
				continue;
			}

			const auto* material = rope.material ? rope.material : build.source.gfx_world->ropeMaterial;
			if (!material)
			{
				ZONETOOL_WARNING("GfxWorld: the rope at %g %g %g has no material and is left out", rope.pos[0], rope.pos[1], rope.pos[2]);
				continue;
			}

			world_surface surface{};
			surface.material = material::use(material, get_world_material_name(material), false);
			surface.source_material = material;
			surface.casts_sun_shadow = true;
			const auto width = rope.minAngle > 0.0f ? rope.minAngle : 1.0f; // 0x14146BBF4
			add_tube(surface, hang(rope.pos, rope.pos2, rope.distance * rest_length), width * 0.5f, std::clamp(rope.slice_count, 3, 16));
			build.surfaces.emplace_back(std::move(surface));
			ZONETOOL_INFO("GfxWorld: rope of \"%s\" from %g %g %g to %g %g %g", material->name, rope.pos[0], rope.pos[1], rope.pos[2], rope.pos2[0], rope.pos2[1], rope.pos2[2]);
		}
	}
}
