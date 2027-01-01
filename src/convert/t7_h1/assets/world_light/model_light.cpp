#include <std_include.hpp>
#include "model_light.hpp"

#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_mesh.hpp>
#include <t7_iw7/parallel.hpp>

namespace zonetool::t7::converter::h1::world_light::model_light
{
	namespace
	{
		constexpr auto max_samples = 24u;

		struct sample
		{
			vector3 position;
			vector3 normal;
		};

		std::vector<sample> read_samples(const XModel* model)
		{
			std::vector<std::array<float, 6>> vertices;
			const auto meshes = iw7::xmodel::lod_meshes(model);
			if (!meshes.empty())
			{
				iw7::xmodel_mesh::model_space_vertices(meshes.front().first, vertices);
			}

			std::vector<sample> result(std::min<std::size_t>(vertices.size(), max_samples));
			for (std::size_t i = 0; i < result.size(); i++)
			{
				const auto& vertex = vertices[i * vertices.size() / result.size()];
				result[i] = {to_vector(vertex.data()), normalize(to_vector(vertex.data() + 3))};
			}

			return result;
		}

		vector3 rotate(const GfxPackedPlacement& placement, const vector3& value)
		{
			return to_vector(placement.axis[0]) * value.x + to_vector(placement.axis[1]) * value.y + to_vector(placement.axis[2]) * value.z;
		}

		float measure_error(const GfxPackedPlacement& placement, const std::vector<sample>& samples, const light_scene& scene)
		{
			const auto count = samples.size();
			std::vector<vector3> normals(count), light(count * count);
			std::ranges::transform(samples, normals.begin(), [&](const sample& value) { return normalize(rotate(placement, value.normal)); });
			for (std::size_t i = 0; i < count; i++)
			{
				const auto position = to_vector(placement.origin) + rotate(placement, samples[i].position) * placement.scale;
				scene.diffuse(position, normals, std::span(light).subspan(i * count, count));
			}

			auto error = 0.0f, total = 0.0f;
			for (std::size_t k = 0; k < count; k++)
			{
				vector3 sum{};
				auto weights = 0.0f;
				for (std::size_t i = 0; i < count; i++)
				{
					const auto facing = std::max(dot(normals[i], normals[k]), 0.0f);
					const auto weight = facing * facing + 0.02f;
					sum = sum + light[i * count + k] * weight;
					weights += weight;
				}

				const auto& own = light[k * count + k];
				const auto shared = sum * (1.0f / weights);
				error += std::abs(own.x - shared.x) + std::abs(own.y - shared.y) + std::abs(own.z - shared.z);
				total += own.x + own.y + own.z;
			}

			return total > 0.0f ? error / total : 0.0f;
		}
	}

	std::vector<float> measure_errors(const gfxworld::world_build& build, const light_scene& scene, const std::span<const unsigned int> instances)
	{
		const auto* placed = build.source.gfx_world->dpvs.smodelDrawInsts;
		std::unordered_map<const XModel*, std::vector<sample>> samples;
		for (const auto index : instances)
		{
			if (!samples.contains(placed[index].model))
			{
				samples.emplace(placed[index].model, read_samples(placed[index].model));
			}
		}

		std::vector<float> errors(instances.size());
		iw7::parallel_for(static_cast<std::uint32_t>(instances.size()), [&](const std::uint32_t i, std::uint32_t)
		{
			const auto& inst = placed[instances[i]];
			errors[i] = measure_error(inst.placement, samples.at(inst.model), scene);
		});

		return errors;
	}
}
