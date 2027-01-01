#include <std_include.hpp>
#include "light_scene.hpp"

#include "../comworld.hpp"
#include "../gfxworld/glass_shadows.hpp"

#include <t7_iw7/map_common.hpp>

namespace zonetool::t7::converter::h1::world_light
{
	light_scene::light_scene(const map_source& source)
		: source_(source)
		, lighting_(source.gfx_world, iw7::map::lighting_state())
		, blockers_(source.gfx_world)
		, clouds_(source.gfx_world)
		, flames_(effects::find_baked_lights(source))
	{
		for (auto i = 0u; i < this->lighting_.volume_count(); i++)
		{
			this->lighting_.load(i);
		}

		const auto* com_world = comworld::get(source);
		if (com_world && com_world->primaryLightCount > 1 && com_world->primaryLights[1].type == target::GFX_LIGHT_TYPE_DIR)
		{
			const auto& sun = com_world->primaryLights[1];
			this->sun_direction_ = normalize(to_vector(sun.dir));
			this->has_sun_ = length(this->sun_direction_) > 0.0f && get_luminance(to_vector(sun.color)) > 0.0f;
		}
	}

	void light_scene::diffuse(const vector3& position, const std::span<const vector3> normals, const std::span<vector3> light) const
	{
		static_assert(sizeof(vector3) == sizeof(float[3]));
		this->lighting_.diffuse(this->find_volume(position), &position.x, reinterpret_cast<const float(*)[3]>(normals.data()), normals.size(),
			reinterpret_cast<float(*)[3]>(light.data()));
		for (auto& value : light)
		{
			value = value * iw7::map::bo3_light_scale;
		}

		for (const auto& source : this->flames_) // without shadows, as in BO3
		{
			const auto offset = to_vector(source.origin.data()) - position;
			const auto distance = length(offset);
			if (distance >= source.radius)
			{
				continue;
			}

			const auto edge = std::min((source.radius - distance) / (source.radius * source.fade), 1.0f);
			const auto falloff = std::min(source.full_distance / std::max(distance, 0.01f), 1.0f);
			const auto level = falloff * falloff * edge * edge * (3.0f - 2.0f * edge) / std::max(distance, 0.01f);
			for (std::size_t i = 0; i < normals.size(); i++)
			{
				light[i] = light[i] + to_vector(source.color.data()) * (std::max(dot(normals[i], offset), 0.0f) * level);
			}
		}
	}

	float light_scene::get_probe_spacing(const vector3& position) const
	{
		return this->lighting_.texel_size(this->find_volume(position), &position.x);
	}

	std::vector<box> light_scene::get_detailed_boxes() const
	{
		std::vector<box> result;
		for (const auto& bounds : this->lighting_.local_boxes())
		{
			if (bounds[6] <= 64.0f)
			{
				result.push_back({to_vector(bounds.data()), to_vector(bounds.data() + 3)});
			}
		}

		return result;
	}

	unsigned int light_scene::find_volume(const vector3& position) const
	{
		return this->lighting_.volume_at(&position.x);
	}

	bool light_scene::has_sun() const
	{
		return this->has_sun_;
	}

	const vector3& light_scene::sun_direction() const
	{
		return this->sun_direction_;
	}

	bool light_scene::sees_sun(const vector3& position, const vector3& normal) const
	{
		const auto start = position + normal + this->sun_direction_;
		const auto& sun = this->sun_direction_;
		return this->has_sun_ && !this->is_blocked(start, start + sun * 131072.0f)
			&& !gfxworld::glass_shadows::is_blocked(this->source_, {start.x, start.y, start.z}, {sun.x, sun.y, sun.z});
	}

	float light_scene::get_cloud_level(const vector3& position) const
	{
		return this->clouds_.level_at(&position.x);
	}

	bool light_scene::has_clouds() const
	{
		return this->clouds_.has_image();
	}

	bool light_scene::is_blocked(const vector3& from, const vector3& to) const
	{
		const double start[3]{from.x, from.y, from.z};
		const double end[3]{to.x, to.y, to.z};
		return this->blockers_.blocked(start, end);
	}

	std::optional<float> light_scene::find_roof(const vector3& ground, const float sky) const
	{
		const double start[3]{ground.x, ground.y, ground.z};
		const double end[3]{ground.x, ground.y, sky};
		const auto share = this->blockers_.last_crossing(start, end);
		return share < 0.0 ? std::nullopt : std::optional(static_cast<float>(start[2] + (end[2] - start[2]) * share));
	}

	float get_luminance(const vector3& color)
	{
		return dot(color, {0.2126f, 0.7152f, 0.0722f});
	}

	vector3 unpack_direction(const std::uint32_t packed)
	{
		const auto unpack = [&](const unsigned int shift)
		{
			return static_cast<float>(packed >> shift & 0x3FF) / 1023.0f * 2.0f - 1.0f;
		};

		return {unpack(0), unpack(10), unpack(20)};
	}
}
