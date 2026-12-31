#include <std_include.hpp>
#include "light_budget.hpp"

namespace zonetool::t7::converter::h1::effects
{
	namespace
	{
		constexpr auto max_drawn_lights = 8; // 0x1405D5AC8, H1 takes the largest by radius over distance (0x1405E3B30)
		constexpr auto kept_for_weapons = 2;
		constexpr auto view_step = 15;
		constexpr auto half_view = 50.0f * std::numbers::pi_v<float> / 180.0f;

		bool is_same(const FxElemDef& first, const FxElemDef& second)
		{
			const auto equal = [](const auto& left, const auto& right)
			{
				return std::memcmp(&left, &right, sizeof(left)) == 0;
			};

			return first.elemType == second.elemType && first.flags == second.flags && first.extraFlags == second.extraFlags
				&& first.visualCount == 1 && second.visualCount == 1 && first.visuals.instance.lightDescription == second.visuals.instance.lightDescription
				&& equal(first.spawn, second.spawn) && equal(first.spawnRange, second.spawnRange) && equal(first.spawnDelayMsec, second.spawnDelayMsec)
				&& equal(first.lifeSpanMsec, second.lifeSpanMsec) && equal(first.spawnOrigin, second.spawnOrigin)
				&& equal(first.spawnOffsetRadius, second.spawnOffsetRadius) && equal(first.spawnOffsetHeight, second.spawnOffsetHeight)
				&& first.visStateIntervalCount == second.visStateIntervalCount && first.visSamples && second.visSamples
				&& std::memcmp(first.visSamples, second.visSamples, (first.visStateIntervalCount + 1) * sizeof(FxElemVisStateSample)) == 0;
		}

		bool is_in_view(const std::array<float, 3>& eye, const float yaw, const placed_light& light)
		{
			const auto x = light.origin[0] - eye[0];
			const auto y = light.origin[1] - eye[1];
			const auto forward = x * std::cos(yaw) + y * std::sin(yaw);
			const auto side = std::abs(x * std::sin(yaw) - y * std::cos(yaw));
			return side * std::cos(half_view) - forward * std::sin(half_view) < light.radius;
		}
	}

	int count_same_lights(const std::span<const FxElemDef> elems, const FxElemDef* light)
	{
		const auto same = [&](const FxElemDef& elem) { return &elem == light || is_same(elem, *light); };
		return &*std::ranges::find_if(elems, same) == light ? static_cast<int>(std::ranges::count_if(elems, same)) : 0;
	}

	float find_light_radius(const FxElemDef* light)
	{
		auto radius = 0.0f;
		for (auto i = 0; light->visSamples && i <= light->visStateIntervalCount; i++)
		{
			radius = std::max(radius, light->visSamples[i].base.lightRadius + std::max(light->visSamples[i].amplitude.lightRadius, 0.0f));
		}

		return radius;
	}

	float find_light_reach(const std::vector<placed_light>& lights)
	{
		constexpr std::size_t budget = max_drawn_lights - kept_for_weapons;
		auto reach = std::numeric_limits<float>::max();
		std::vector<float> distances;
		for (const auto& [eye, radius] : lights)
		{
			for (auto angle = 0; angle < 360; angle += view_step)
			{
				distances.clear();
				for (const auto& light : lights)
				{
					if (is_in_view(eye, static_cast<float>(angle) * std::numbers::pi_v<float> / 180.0f, light))
					{
						distances.push_back(std::hypot(light.origin[0] - eye[0], light.origin[1] - eye[1], light.origin[2] - eye[2]) / light.radius);
					}
				}

				if (distances.size() > budget)
				{
					std::ranges::nth_element(distances, distances.begin() + budget);
					reach = std::min(reach, distances[budget]);
				}
			}
		}

		return reach == std::numeric_limits<float>::max() ? 0.0f : reach;
	}

	void limit_light_reach(const element_context& context, target::FxElemDef& result)
	{
		if (context.light_reach <= 0.0f || !is_always_there(context.elem))
		{
			return;
		}

		const auto reach = context.light_reach * find_light_radius(context.elem);
		if (result.spawnRange.amplitude == 0.0f || result.spawnRange.base + result.spawnRange.amplitude > reach) // 0 has no limit (0x1402FCE41)
		{
			result.spawnRange.amplitude = std::max(reach - result.spawnRange.base, 1.0f);
		}
	}
}
