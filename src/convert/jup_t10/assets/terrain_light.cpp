#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_light.hpp"

#include <DirectXPackedVector.h>

namespace zonetool::jup::converter::t10::terrain_light
{
	namespace target = zonetool::t10;

	namespace
	{
		template <typename T>
		std::span<const T> read_page(const target::DataBlob& blob, const unsigned int index)
		{
			const auto& page = blob.bufferPages[index];
			return {reinterpret_cast<const T*>(blob.data + page.offset), static_cast<std::size_t>(page.stride) * page.count / sizeof(T)};
		}

		struct leaf_brick
		{
			unsigned int node;
			float size;
			std::array<float, 3> origin;
		};

		struct probe_light
		{
			std::array<float, 3> ambient;
			std::array<std::array<float, 8>, 3> ratios;
		};

		std::optional<leaf_brick> find_leaf(const target::GfxLightGridChunk& chunk, const std::array<float, 3>& position)
		{
			const auto top_nodes = read_page<target::GfxLightGridTopLevelNode>(chunk.blob, 0);
			const auto roots = read_page<unsigned int>(chunk.blob, 1);
			const auto nodes = read_page<target::GfxLightGridInternalNode>(chunk.blob, 2);

			std::array<int, 3> cell{};
			for (auto axis = 0u; axis < 3; axis++)
			{
				cell[axis] = static_cast<int>(std::floor((position[axis] - chunk.min[axis]) / chunk.cellSize));
				if (cell[axis] < 0 || cell[axis] >= static_cast<int>(chunk.dim[axis]))
				{
					return {};
				}
			}

			const auto& top = top_nodes[cell[1] * chunk.dim[0] + cell[0]];
			if (cell[2] < top.minLayer || cell[2] > top.maxLayer)
			{
				return {};
			}

			leaf_brick result{.node = roots[top.firstRoot + (cell[2] - top.minLayer)], .size = chunk.cellSize, .origin = {}};
			for (auto axis = 0u; axis < 3; axis++)
			{
				result.origin[axis] = chunk.min[axis] + cell[axis] * chunk.cellSize;
			}

			while (true)
			{
				const auto child_size = result.size / 4.0f;
				std::array<unsigned int, 3> child{};
				for (auto axis = 0u; axis < 3; axis++)
				{
					child[axis] = static_cast<unsigned int>(std::clamp((position[axis] - result.origin[axis]) / child_size, 0.0f, 3.0f));
				}

				const auto half = child[2] >> 1;
				const auto bit = child[0] + 4 * child[1] + 16 * (child[2] & 1);
				const auto mask = nodes[result.node].childMask[half];
				if (!(mask >> bit & 1))
				{
					return result;
				}

				result.node = nodes[result.node].firstChild[half] + std::popcount(mask & ((1u << bit) - 1));
				result.size = child_size;
				for (auto axis = 0u; axis < 3; axis++)
				{
					result.origin[axis] += child[axis] * child_size;
				}
			}
		}

		std::optional<probe_light> read_probe(const target::GfxLightGridChunk& chunk, const unsigned int index)
		{
			if (index >= chunk.probeCount)
			{
				return {};
			}

			const auto* data = chunk.blobs[0].data + index * std::size_t{32};
			DirectX::PackedVector::XMFLOAT3PK packed;
			std::memcpy(&packed, data, sizeof(packed));
			if (!packed.v)
			{
				return {};
			}

			probe_light result{};
			DirectX::XMFLOAT3 ambient;
			DirectX::XMStoreFloat3(&ambient, DirectX::PackedVector::XMLoadFloat3PK(&packed));
			result.ambient = {ambient.x, ambient.y, ambient.z};
			for (auto channel = 0u; channel < 3; channel++)
			{
				for (auto i = 0u; i < 8; i++)
				{
					result.ratios[channel][i] = data[4 + channel * 8 + i] / 127.5f - 1.0f;
				}
			}
			return result;
		}

		std::array<float, 8> make_normal_weights(const std::array<float, 3>& normal)
		{
			const auto [x, y, z] = normal;
			return {0.5642f * y, 0.5642f * z, 0.5642f * x, 0.6107f * x * y, 0.6107f * y * z, 0.17631f * (3.0f * z * z - 1.0f), 0.6107f * x * z,
				0.30535f * (x * x - y * y)};
		}

		std::optional<std::array<float, 3>> sample_chunk(const target::GfxLightGridChunk& chunk, const std::array<float, 3>& position,
			const std::array<float, 3>& normal)
		{
			const auto leaf = find_leaf(chunk, position);
			if (!leaf)
			{
				return {};
			}

			const auto step_count = 1u << read_page<unsigned int>(chunk.blob, 3)[leaf->node];
			const auto first_probe = read_page<unsigned int>(chunk.blob, 4)[leaf->node];
			const auto probe_indices = read_page<unsigned int>(chunk.blob, 5);
			const auto row = step_count + 1;

			std::array<unsigned int, 3> base{};
			std::array<float, 3> fraction{};
			for (auto axis = 0u; axis < 3; axis++)
			{
				const auto offset = std::clamp((position[axis] - leaf->origin[axis]) / leaf->size, 0.0f, 1.0f) * step_count;
				base[axis] = std::min(static_cast<unsigned int>(offset), step_count - 1);
				fraction[axis] = offset - base[axis];
			}

			const auto normal_weights = make_normal_weights(normal);
			std::array<float, 3> result{};
			auto total_weight = 0.0f;
			for (auto corner = 0u; corner < 8; corner++)
			{
				const std::array<unsigned int, 3> side = {corner & 1, corner >> 1 & 1, corner >> 2 & 1};
				auto weight = 1.0f;
				for (auto axis = 0u; axis < 3; axis++)
				{
					weight *= side[axis] ? fraction[axis] : 1.0f - fraction[axis];
				}

				const auto slot = first_probe + base[0] + side[0] + row * (base[1] + side[1] + row * (base[2] + side[2]));
				const auto probe = slot < probe_indices.size() ? read_probe(chunk, probe_indices[slot]) : std::nullopt;
				if (!probe)
				{
					continue;
				}

				total_weight += weight;
				for (auto channel = 0u; channel < 3; channel++)
				{
					const auto directional = std::inner_product(normal_weights.begin(), normal_weights.end(), probe->ratios[channel].begin(), 0.2821f);
					result[channel] += weight * probe->ambient[channel] * std::max(directional, 0.0f);
				}
			}

			if (total_weight < 0.0001f)
			{
				return {};
			}

			for (auto& value : result)
			{
				value /= total_weight;
			}
			return result;
		}
	}

	std::optional<std::array<float, 3>> sample_irradiance(const target::GfxLightGridChunkList& grid, const std::array<float, 3>& position,
		const std::array<float, 3>& normal)
	{
		for (auto i = 0u; i < grid.chunkCount; i++)
		{
			const auto& chunk = *grid.chunks[i];
			const auto is_resident = chunk.blob.data && chunk.blobCount && chunk.blobs[0].data && chunk.blob.layout >> 9 == 8;
			if (const auto light = is_resident ? sample_chunk(chunk, position, normal) : std::nullopt)
			{
				return light;
			}
		}
		return {};
	}
}
