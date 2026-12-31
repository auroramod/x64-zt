#include <std_include.hpp>

#include "../include.hpp"
#include "light_volume.hpp"
#include "xsurface.hpp"

#include <DirectXPackedVector.h>

#include <execution>
#include <numeric>
#include <queue>

namespace zonetool::iw8::converter::iw9::light_volume
{
	namespace
	{
		namespace target = zonetool::iw9;

		using texel = std::array<std::uint32_t, 4>;

		enum atlas_limits : unsigned int
		{
			atlas_width = 64,
			atlas_depth = 16, // stock mp_shipment_iw9
			max_samples = 512,
		};

		struct model_data
		{
			std::string pixels;
			std::span<const texel> texels;
			unsigned int first_surface;
			unsigned int first_probe;

			const DirectX::PackedVector::HALF* probe(const unsigned int index) const
			{
				return reinterpret_cast<const DirectX::PackedVector::HALF*>(&this->texels[this->first_probe]) + 32ull * index;
			}
		};

		std::optional<model_data> read_model_data(const GfxWorld* world)
		{
			const auto* image = static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, "iw7_static_model_data"));
			auto pixels = image ? get_image_pixels(image) : std::nullopt;
			if (!pixels)
			{
				return {};
			}

			model_data data{std::move(*pixels)};
			data.texels = {reinterpret_cast<const texel*>(data.pixels.data()), data.pixels.size() / sizeof(texel)};
			const auto& smodels = world->smodels;
			if (data.texels.empty() || data.texels[0][0] != 1 || data.texels[0][1] != 1 + smodels.instanceCount
				|| data.texels[0][2] != data.texels[0][1] + smodels.surfaceCount || data.texels[0][2] >= data.texels.size())
			{
				ZONETOOL_WARNING("the native static model data has an unknown layout, the small light volumes are used");
				return {};
			}

			data.first_surface = data.texels[0][1];
			data.first_probe = data.texels[0][2];
			return data;
		}

		model_shape read_shape(const GfxWorldStaticModels& smodels, const unsigned int index, const model_data& data)
		{
			model_shape shape;
			const auto* model = smodels.models[index].model;
			const auto& expansion = smodels.smodelExpansionData[index];
			if (!model || !expansion.numLods || !model->lodInfo[0].modelSurfsStaging)
			{
				return shape;
			}

			const auto surfaces = xsurface::read_positions(model->lodInfo[0].modelSurfsStaging);
			for (auto i = 0u; i < std::min<std::size_t>(expansion.lodInfo[0].surfCount, surfaces.size()); i++)
			{
				const auto surface = expansion.firstStaticModelSurfaceIndex + expansion.lodInfo[0].surfOffset + i;
				const auto first_vertex = data.texels[data.first_surface + surface][0];
				if (first_vertex + surfaces[i].size() > data.texels.size())
				{
					return {};
				}

				for (auto v = 0u; v < surfaces[i].size(); v++)
				{
					auto position = surfaces[i][v];
					for (auto a = 0; a < 3; a++)
					{
						const auto size = std::max(model->bounds.halfSize[a] * 2.0f, 1.0f);
						position[a] = std::clamp((position[a] - model->bounds.midPoint[a]) / size + 0.5f, 0.0f, 1.0f);
					}

					shape.positions.emplace_back(position);
					shape.vertices.emplace_back(first_vertex + v);
				}
			}

			const auto step = shape.vertices.size() / max_samples + 1;
			const auto count = (shape.vertices.size() + step - 1) / step;
			for (auto i = 0ull; i < count; i++)
			{
				shape.positions[i] = shape.positions[i * step];
				shape.vertices[i] = shape.vertices[i * step];
			}

			shape.positions.resize(count);
			shape.vertices.resize(count);
			return shape;
		}

		float vertex_light(const model_data& data, const volume& volume, const unsigned int vertex, const unsigned int coefficient)
		{
			const auto indices = data.texels[vertex][2];
			const auto weights = data.texels[vertex][3] ? data.texels[vertex][3] : 0xFFu;
			auto result = 0.0f;
			for (auto i = 0u; i < 4; i++)
			{
				const auto weight = static_cast<float>(weights >> (8 * i) & 0xFF) / 255.0f;
				const auto index = std::min(indices >> (8 * i) & 0xFF, volume.probe_count - 1);
				const auto value = DirectX::PackedVector::XMConvertHalfToFloat(data.probe(volume.first_probe + index)[coefficient]);
				result += std::isfinite(value) ? value * weight : 0.0f;
			}

			return result;
		}

		std::vector<float> vertex_lights(const model_data& data, const volume& volume, const std::span<const unsigned int> coefficients)
		{
			std::vector<float> result(volume.shape->vertices.size());
			for (const auto coefficient : coefficients)
			{
				for (auto v = 0u; v < result.size(); v++)
				{
					result[v] += vertex_light(data, volume, volume.shape->vertices[v], coefficient);
				}
			}

			return result;
		}

		struct cell_weights
		{
			std::array<unsigned int, 8> cells;
			std::array<float, 8> weights;
		};

		cell_weights get_cell_weights(const std::array<float, 3>& position, const dimensions& size)
		{
			std::array<unsigned int, 3> low{};
			std::array<float, 3> fraction{};
			for (auto a = 0; a < 3; a++)
			{
				const auto value = position[a] * static_cast<float>(size[a] - 1);
				low[a] = std::min(static_cast<unsigned int>(value), size[a] > 1 ? size[a] - 2 : 0);
				fraction[a] = value - static_cast<float>(low[a]);
			}

			cell_weights result{};
			for (auto corner = 0u; corner < 8; corner++)
			{
				auto weight = 1.0f;
				std::array<unsigned int, 3> cell{};
				for (auto a = 0; a < 3; a++)
				{
					const auto high = corner >> a & 1;
					cell[a] = std::min(low[a] + high, size[a] - 1);
					weight *= high ? fraction[a] : 1.0f - fraction[a];
				}

				result.cells[corner] = (cell[2] * size[1] + cell[1]) * size[0] + cell[0];
				result.weights[corner] = weight;
			}

			return result;
		}

		std::vector<cell_weights> get_weights(const model_shape& shape, const dimensions& size)
		{
			std::vector<cell_weights> result(shape.positions.size());
			std::ranges::transform(shape.positions, result.begin(), [&](const auto& position) { return get_cell_weights(position, size); });
			return result;
		}

		float sample_cells(const std::vector<float>& cells, const cell_weights& weights)
		{
			auto result = 0.0f;
			for (auto i = 0; i < 8; i++)
			{
				result += cells[weights.cells[i]] * weights.weights[i];
			}

			return result;
		}

		std::vector<float> fit_cells(const std::vector<cell_weights>& weights, const std::vector<float>& values, const std::size_t cell_count)
		{
			const auto mean = std::accumulate(values.begin(), values.end(), 0.0f) / static_cast<float>(values.size());
			std::vector<float> cells(cell_count, mean);
			for (auto iteration = 0; iteration < 8; iteration++)
			{
				std::vector<float> change(cell_count);
				std::vector<float> total(cell_count);
				for (auto v = 0u; v < values.size(); v++)
				{
					const auto difference = values[v] - sample_cells(cells, weights[v]);
					for (auto i = 0; i < 8; i++)
					{
						change[weights[v].cells[i]] += difference * weights[v].weights[i];
						total[weights[v].cells[i]] += weights[v].weights[i];
					}
				}

				for (auto i = 0u; i < cell_count; i++)
				{
					cells[i] += total[i] > 0.0f ? change[i] / total[i] : 0.0f;
				}
			}

			return cells;
		}

		float get_error(const std::vector<float>& values, const std::vector<float>& expected)
		{
			auto error = 0.0f;
			for (auto i = 0u; i < values.size(); i++)
			{
				const auto stops = std::log2(std::max(values[i], 0.01f) / std::max(expected[i], 0.01f));
				error += stops * stops;
			}

			return error / static_cast<float>(values.size());
		}

		std::vector<float> sample_all(const std::vector<float>& cells, const std::vector<cell_weights>& weights)
		{
			std::vector<float> result(weights.size());
			std::ranges::transform(weights, result.begin(), [&](const auto& value) { return sample_cells(cells, value); });
			return result;
		}

		std::size_t cell_count(const dimensions& size)
		{
			return static_cast<std::size_t>(size[0]) * size[1] * size[2];
		}

		float fit_error(const volume& volume, const dimensions& size)
		{
			const auto weights = get_weights(*volume.shape, size);
			return get_error(sample_all(fit_cells(weights, volume.luminance, cell_count(size)), weights), volume.luminance);
		}

		unsigned int next_size(const unsigned int size)
		{
			return size < 4 ? size + 1 : std::min(size + 2, 8u);
		}

		std::optional<growth> find_growth(const volume& volume, const unsigned int index)
		{
			std::optional<growth> best;
			for (auto axes = 1u; axes < 8; axes++)
			{
				auto size = volume.size;
				for (auto a = 0; a < 3; a++)
				{
					size[a] = axes >> a & 1 ? next_size(size[a]) : size[a];
				}

				if (size == volume.size)
				{
					continue;
				}

				const auto error = fit_error(volume, size);
				const auto gain = (volume.error - error) * volume.area / static_cast<float>(cell_count(size) - cell_count(volume.size));
				if (gain > 0.0f && (!best || gain > best->gain))
				{
					best = growth{gain, index, size, error};
				}
			}

			return best;
		}

		std::optional<unsigned int> pack(std::vector<volume>& volumes)
		{
			std::vector<unsigned int> order(volumes.size());
			std::iota(order.begin(), order.end(), 0u);
			std::ranges::stable_sort(order, std::greater{}, [&](const unsigned int index) { return cell_count(volumes[index].size); });

			std::array<std::uint64_t, atlas_width * atlas_depth> rows{};
			std::map<dimensions, unsigned int> first_rows;
			auto depth = 0u;
			for (const auto index : order)
			{
				auto& volume = volumes[index];
				const auto& size = volume.size;
				auto placed = false;
				for (auto& row = first_rows[size]; !placed; row += placed ? 0 : 1)
				{
					const auto y = row % atlas_width;
					const auto z = row / atlas_width;
					if (z + size[2] > atlas_depth)
					{
						return {};
					}

					if (y + size[1] > atlas_width)
					{
						continue;
					}

					auto used = 0ull;
					for (auto i = 0u; i < size[1] * size[2]; i++)
					{
						used |= rows[(z + i / size[1]) * atlas_width + y + i % size[1]];
					}

					for (auto x = 0u; x + size[0] <= atlas_width && !placed; x++)
					{
						const auto cells = ((1ull << size[0]) - 1) << x;
						if (used & cells)
						{
							continue;
						}

						for (auto i = 0u; i < size[1] * size[2]; i++)
						{
							rows[(z + i / size[1]) * atlas_width + y + i % size[1]] |= cells;
						}

						volume.start = {x, y, z};
						depth = std::max(depth, z + size[2]);
						placed = true;
					}
				}
			}

			return depth;
		}

		void grow_volumes(std::vector<volume>& volumes, const std::size_t budget)
		{
			std::vector<std::optional<growth>> candidates(volumes.size());
			std::for_each(std::execution::par, candidates.begin(), candidates.end(), [&](auto& candidate)
			{
				const auto index = static_cast<unsigned int>(&candidate - candidates.data());
				auto& volume = volumes[index];
				if (volume.luminance.empty())
				{
					return;
				}

				volume.error = fit_error(volume, volume.size);
				candidate = find_growth(volume, index);
			});

			std::priority_queue<growth> queue;
			for (const auto& candidate : candidates)
			{
				if (candidate)
				{
					queue.push(*candidate);
				}
			}

			auto used = volumes.size();
			while (!queue.empty())
			{
				const auto best = queue.top();
				queue.pop();
				auto& volume = volumes[best.volume];
				const auto cost = cell_count(best.size) - cell_count(volume.size);
				if (used + cost > budget)
				{
					continue;
				}

				used += cost;
				volume.size = best.size;
				volume.error = best.error;
				if (const auto next = find_growth(volume, best.volume))
				{
					queue.push(*next);
				}
			}
		}

		sh_probe average_probe(const model_data& data, const volume& volume)
		{
			sh_probe result{};
			for (auto i = 0u; i < volume.probe_count; i++)
			{
				for (auto k = 0u; k < result.size(); k++)
				{
					const auto value = DirectX::PackedVector::XMConvertHalfToFloat(data.probe(volume.first_probe + i)[k]);
					result[k] += std::isfinite(value) ? value / static_cast<float>(volume.probe_count) : 0.0f;
				}
			}

			return result;
		}

		std::vector<sh_probe> fit_probes(const model_data& data, const volume& volume)
		{
			std::vector<sh_probe> result(cell_count(volume.size));
			if (volume.luminance.empty())
			{
				std::ranges::fill(result, average_probe(data, volume));
				return result;
			}

			const auto weights = get_weights(*volume.shape, volume.size);
			for (auto k = 0u; k < sh_probe{}.size(); k++)
			{
				const auto cells = fit_cells(weights, vertex_lights(data, volume, std::array{k}), result.size());
				for (auto i = 0u; i < result.size(); i++)
				{
					result[i][k] = k % 9 ? cells[i] : std::max(cells[i], 0.0f);
				}
			}

			return result;
		}

		void write_probe(const sh_probe& probe, const dimensions& cell, target::GfxLightGridAtlas* atlas)
		{
			using namespace DirectX;

			PackedVector::XMFLOAT3PK packed{};
			PackedVector::XMStoreFloat3PK(&packed, XMVectorSet(probe[0], probe[9], probe[18], 0.0f));
			reinterpret_cast<std::uint32_t*>(atlas->images[0].pixels)[(cell[2] * atlas_width + cell[1]) * atlas_width + cell[0]] = packed.v;

			XMFLOAT3 light{};
			XMStoreFloat3(&light, PackedVector::XMLoadFloat3PK(&packed));
			const std::array base{light.x, light.y, light.z};
			constexpr std::array coefficients{2u, 6u, 1u, 3u, 7u, 5u, 8u, 4u};
			for (auto slot = 0u; slot < 24; slot++)
			{
				const auto tile = slot / 4;
				const auto channel = slot % 3;
				const auto coefficient = coefficients[slot / 3];
				const auto x = tile % 2 * atlas_width + cell[0];
				const auto y = tile / 2 * atlas_width + cell[1];
				const auto scale = 1.0f / std::sqrt(coefficient < 4 ? 3.0f : 5.0f);
				const auto ratio = base[channel] > 0.0f ? probe[channel * 9 + coefficient] / base[channel] * scale : 0.0f;
				const auto offset = ((cell[2] * atlas_width * 3 + y) * atlas_width * 2 + x) * 4 + slot % 4;
				atlas->images[1].pixels[offset] = static_cast<char>(std::lround(std::clamp(ratio * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f));
			}
		}

		void resize_image(target::GfxImageRaw& image, const unsigned int tiles_x, const unsigned int tiles_y, const unsigned int depth,
			utils::memory::allocator& allocator)
		{
			image.desc.width = static_cast<unsigned short>(tiles_x * atlas_width);
			image.desc.height = static_cast<unsigned short>(tiles_y * atlas_width);
			image.desc.depth = static_cast<unsigned short>(depth);
			image.desc.totalSize = 4 * tiles_x * atlas_width * tiles_y * atlas_width * depth;
			image.pixels = allocator.allocate_array<char>(image.desc.totalSize);
		}

		float source_error(const volume& volume, const GfxLightGridVolumeAtlasDataTemp& atlas, const unsigned int index)
		{
			using namespace DirectX;

			const auto& params = atlas.m_packingParams[index];
			const dimensions size{params.m_volumeSize[0], params.m_volumeSize[1], params.m_volumeSize[2]};
			const std::array<unsigned int, 3> texture{atlas.m_widthAndHeight, atlas.m_widthAndHeight, atlas.m_depth};
			dimensions start{};
			for (auto a = 0; a < 3; a++)
			{
				start[a] = static_cast<unsigned int>(params.m_uvBias[a] * static_cast<float>(texture[a]));
			}

			std::vector<float> cells(cell_count(size));
			for (auto i = 0u; i < cells.size(); i++)
			{
				const auto x = start[0] + i % size[0];
				const auto y = start[1] + i / size[0] % size[1];
				const auto z = start[2] + i / size[0] / size[1];
				PackedVector::XMFLOAT3PK packed{};
				std::memcpy(&packed.v, atlas.m_textures[0].pixels + 4ull * ((z * texture[1] + y) * texture[0] + x), sizeof(packed.v));
				XMFLOAT3 light{};
				XMStoreFloat3(&light, PackedVector::XMLoadFloat3PK(&packed));
				cells[i] = light.x + light.y + light.z;
			}

			return get_error(sample_all(cells, get_weights(*volume.shape, size)), volume.luminance);
		}

		std::string describe_error(std::vector<float> errors)
		{
			std::ranges::sort(errors);
			const auto at = [&](const std::size_t percent) { return std::sqrt(errors[errors.size() * percent / 100]); };
			return errors.empty() ? "none" : std::format("{:.2f}/{:.2f}/{:.2f}", at(50), at(90), at(99));
		}

		bool is_model_space(const GfxStaticModelLightGridVolume& volume, const XModel* model)
		{
			std::array<float, 3> scales{};
			for (auto a = 0; a < 3; a++)
			{
				const auto& row = volume.volumeTransform[a];
				const auto length = std::sqrt(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
				scales[a] = length * std::max(model->bounds.halfSize[a] * 2.0f, 1.0f);
			}

			const auto [low, high] = std::ranges::minmax(scales);
			return low > 0.0f && high < low * 1.01f;
		}
	}

	bool refine(const GfxWorld* world, const GfxGpuLightGridTransientData& source, target::GfxTransientLightGrid& result,
		utils::memory::allocator& allocator)
	{
		const auto& smodels = world->smodels;
		const auto* source_atlas = source.tempLightGridVolumeData;
		if (!result.atlas || !source_atlas || source.staticModelVolumeCount != smodels.instanceCount)
		{
			return false;
		}

		const auto data = read_model_data(world);
		if (!data)
		{
			return false;
		}

		std::vector<model_shape> shapes(smodels.modelCount);
		for (auto i = 0u; i < smodels.modelCount; i++)
		{
			shapes[i] = read_shape(smodels, i, *data);
		}

		std::vector<volume> volumes(smodels.instanceCount);
		auto unfit = 0u;
		for (auto i = 0u; i < smodels.collectionCount; i++)
		{
			const auto& collection = smodels.collections[i];
			for (auto instance = collection.firstInstance; instance < collection.firstInstance + collection.instanceCount; instance++)
			{
				auto& volume = volumes[instance];
				const auto& texel = data->texels[1ull + instance];
				volume.first_probe = static_cast<unsigned int>(std::bit_cast<float>(texel[1]));
				volume.probe_count = std::max(static_cast<unsigned int>(std::bit_cast<float>(texel[3])), 1u);

				const auto* model = smodels.models[collection.smodelIndex].model;
				const auto& shape = shapes[collection.smodelIndex];
				if (shape.vertices.empty() || !is_model_space(source.staticModelVolumes[instance], model)
					|| smodels.modelStaticIndirection[instance].lightingInstanceIndirection != instance)
				{
					unfit++;
					continue;
				}

				volume.shape = &shape;
				volume.luminance = vertex_lights(*data, volume, std::array{0u, 9u, 18u});
				std::array<float, 3> extents{};
				for (auto a = 0; a < 3; a++)
				{
					extents[a] = model->bounds.halfSize[a] * 2.0f * smodels.smodelInstanceData[instance].scale;
				}

				std::ranges::sort(extents);
				volume.area = std::max(extents[1] * extents[2], 1.0f);
			}
		}

		const auto unsized = volumes;
		std::optional<unsigned int> depth;
		for (auto budget = 1ull * atlas_width * atlas_width * atlas_depth; !depth; budget = budget * 19 / 20)
		{
			if (budget <= volumes.size())
			{
				return false;
			}

			volumes = unsized;
			grow_volumes(volumes, budget);
			depth = pack(volumes);
		}

		std::vector<float> old_errors;
		std::vector<float> new_errors;
		for (auto i = 0u; i < volumes.size(); i++)
		{
			if (!volumes[i].luminance.empty())
			{
				old_errors.emplace_back(source_error(volumes[i], *source_atlas, i));
				new_errors.emplace_back(volumes[i].error);
			}
		}

		auto* atlas = result.atlas;
		atlas->widthAndHeight = atlas_width;
		atlas->depth = *depth;
		resize_image(atlas->images[0], 1, 1, *depth, allocator);
		resize_image(atlas->images[1], 2, 3, *depth, allocator);

		auto* packing = reinterpret_cast<LightGridVolumePackingParams*>(atlas->unknown60);
		auto* model_volumes = reinterpret_cast<GfxStaticModelLightGridVolume*>(result.unknown18);
		const std::array<float, 3> texture_size{atlas_width, atlas_width, static_cast<float>(*depth)};
		auto first_probe = 0u;
		for (auto i = 0u; i < volumes.size(); i++)
		{
			const auto& volume = volumes[i];
			const auto probes = fit_probes(*data, volume);
			for (auto cell = 0u; cell < probes.size(); cell++)
			{
				write_probe(probes[cell], {volume.start[0] + cell % volume.size[0], volume.start[1] + cell / volume.size[0] % volume.size[1],
					volume.start[2] + cell / volume.size[0] / volume.size[1]}, atlas);
			}

			for (auto a = 0; a < 3; a++)
			{
				packing[i].m_uvScale[a] = static_cast<float>(volume.size[a] - 1) / texture_size[a];
				packing[i].m_uvBias[a] = (static_cast<float>(volume.start[a]) + 0.5f) / texture_size[a];
				packing[i].m_volumeSize[a] = static_cast<unsigned char>(volume.size[a]);
				model_volumes[i].m_volumeSize[a] = static_cast<unsigned short>(volume.size[a]);
			}

			model_volumes[i].firstProbe = first_probe;
			model_volumes[i].singleProbe = probes.size() == 1 ? first_probe : 0xFFFFFFFF;
			first_probe += static_cast<unsigned int>(probes.size());
		}

		ZONETOOL_INFO("gfxworld \"%s\": %zu static model light volumes are fitted to the vertex light, %u cells, depth %u, error p50/p90/p99 %s stops (source %s), %u without vertices",
			world->name, volumes.size(), first_probe, *depth, describe_error(new_errors).data(), describe_error(old_errors).data(), unfit);
		return true;
	}
}
