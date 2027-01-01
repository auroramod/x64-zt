#include <std_include.hpp>
#include "decal_order.hpp"

#include "material.hpp"

#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_mesh.hpp>

namespace zonetool::t7::converter::h1::decal_order
{
	namespace
	{
		namespace stage = zonetool::t7::converter::iw7;

		constexpr std::array<std::uint8_t, 10> keys
		{
			target::MTL_SORTKEY_DECAL_BOTTOM_1, target::MTL_SORTKEY_DECAL_BOTTOM_2, target::MTL_SORTKEY_DECAL_BOTTOM_3, target::MTL_SORTKEY_DECAL_STATIC,
			target::MTL_SORTKEY_DECAL_MID_1, target::MTL_SORTKEY_DECAL_MID_2, target::MTL_SORTKEY_DECAL_MID_3,
			target::MTL_SORTKEY_DECAL_TOP_1, target::MTL_SORTKEY_DECAL_TOP_2, target::MTL_SORTKEY_DECAL_TOP_3,
		};

		using decal_layer = std::pair<const Material*, int>;
		using cell = std::pair<std::uint64_t, std::uint32_t>; // place, index of the layer

		struct vector3
		{
			float x, y, z;
		};

		std::unordered_map<const Material*, bool> decals;
		std::vector<decal_layer> layers; // of each world surface and of each model material, in draw order
		std::map<decal_layer, std::uint32_t> indices; // of the models
		std::map<std::size_t, std::uint32_t> surface_indices;
		std::vector<float> overlaps; // area, first layer * count + second layer
		std::map<int, int, std::greater<>> ranks; // BO3 draws the highest layer first (0x141CA0442)
		std::vector<int> layer_keys;
		std::unordered_map<std::string, int> named_keys;

		bool is_decal(const Material* material)
		{
			const auto [entry, inserted] = decals.try_emplace(material, false);
			if (inserted)
			{
				entry->second = material && material::is_decal(material);
			}

			return entry->second;
		}

		int get_pass(const Material* material) // BO3 lights the surface and its projected decals before the transparent regions
		{
			if (material->techniqueSet && (material->techniqueSet->renderFlags & TECHSET_FLAG_DEFERRED))
			{
				return 0; // the G-buffer list, whatever its region (0x141CF5350)
			}

			return material->cameraRegion >= CAMERA_REGION_LIT_TRANS && material->cameraRegion < CAMERA_REGION_COUNT ? 0x200 : 0;
		}

		decal_layer get_model_layer(const Material* material)
		{
			return {material, material->info.layerSortDecal - get_pass(material)};
		}

		int get_layer(const gfxworld::world_surface& surface)
		{
			constexpr auto projected_pass = 0x100; // after all other decals (0x141C68845)
			return surface.decal_layer - (surface.is_projected ? projected_pass : get_pass(surface.source_material));
		}

		vector3 subtract(const vector3& a, const vector3& b)
		{
			return {a.x - b.x, a.y - b.y, a.z - b.z};
		}

		vector3 cross(const vector3& a, const vector3& b)
		{
			return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
		}

		std::uint64_t get_place(const std::array<float, 3>& point, const std::uint64_t axis, const bool positive, const float size, const bool shifted)
		{
			std::uint64_t place = axis << 2 | (positive ? 2 : 0) | (shifted ? 1 : 0);
			for (auto i = 0u; i < point.size(); i++)
			{
				const auto value = i == axis ? point[i] / (size * 0.25f) + (shifted ? 0.5f : 0.0f) : point[i] / size;
				place = place << 20 | (static_cast<std::uint64_t>(static_cast<std::int64_t>(std::floor(value))) & 0xFFFFF);
			}

			return place;
		}

		void add_cells(const std::span<const float> triangles, const std::span<const float> alphas, const float size, const std::uint32_t layer, std::vector<cell>& cells)
		{
			constexpr auto golden_ratio = 0.618034f;
			constexpr auto least_alpha = 0.05f; // no one sees the order under it
			const auto first = cells.size();
			for (std::size_t i = 0; i + 9 <= triangles.size(); i += 9)
			{
				std::array<vector3, 3> points;
				std::memcpy(points.data(), &triangles[i], sizeof(points));
				const auto normal = cross(subtract(points[1], points[0]), subtract(points[2], points[0]));
				const std::array<float, 3> direction{normal.x, normal.y, normal.z};
				const auto axis = std::ranges::max_element(direction, {}, [](const float value) { return std::fabs(value); }) - direction.begin();
				const auto area = std::hypot(normal.x, normal.y, normal.z) * 0.5f;
				const auto count = static_cast<int>(std::min(area * 2.0f / (size * size), 4096.0f)) + 1;
				for (auto sample = 0; sample < count; sample++)
				{
					const auto along = std::sqrt((static_cast<float>(sample) + 0.5f) / static_cast<float>(count));
					const auto across = std::fmod(static_cast<float>(sample) * golden_ratio + 0.5f, 1.0f);
					const std::array weights{1.0f - along, along * (1.0f - across), along * across};
					std::array<float, 3> point{};
					auto alpha = alphas.empty() ? 1.0f : 0.0f;
					for (auto corner = 0; corner < 3; corner++)
					{
						alpha += alphas.empty() ? 0.0f : alphas[i / 3 + corner] * weights[corner];
						for (auto k = 0; k < 3; k++)
						{
							point[k] += triangles[i + corner * 3 + k] * weights[corner];
						}
					}

					if (alpha < least_alpha)
					{
						continue;
					}

					for (const auto shifted : {false, true})
					{
						cells.emplace_back(get_place(point, axis, direction[axis] > 0.0f, size, shifted), layer);
					}
				}
			}

			std::sort(cells.begin() + first, cells.end());
			cells.erase(std::unique(cells.begin() + first, cells.end()), cells.end());
		}

		void find_overlaps(std::vector<cell>& cells, const float size)
		{
			std::ranges::sort(cells);
			for (auto begin = cells.begin(); begin != cells.end();)
			{
				const auto end = std::find_if(begin, cells.end(), [&](const cell& other) { return other.first != begin->first; });
				for (auto lower = begin; lower != end; ++lower)
				{
					for (auto upper = std::next(lower); upper != end; ++upper)
					{
						if (layers[lower->second].second != layers[upper->second].second)
						{
							overlaps[lower->second * layers.size() + upper->second] += size * size;
						}
					}
				}

				begin = end;
			}
		}

		std::vector<float> get_triangles(const gfxworld::world_surface& surface)
		{
			std::vector<float> triangles;
			triangles.reserve(surface.indices.size() * 3);
			for (const auto index : surface.indices)
			{
				const auto& xyz = surface.vertices[index].xyz;
				triangles.insert(triangles.end(), std::begin(xyz), std::end(xyz));
			}

			return triangles;
		}

		std::vector<float> get_alphas(const gfxworld::world_surface& surface)
		{
			std::vector<float> alphas;
			alphas.reserve(surface.indices.size());
			std::ranges::transform(surface.indices, std::back_inserter(alphas), [&](const auto index)
			{
				return static_cast<float>(surface.vertices[index].color.array[3]) / 255.0f;
			});
			if (std::ranges::none_of(alphas, [](const float alpha) { return alpha > 0.0f; })) // not in use
			{
				alphas.clear();
			}

			return alphas;
		}

		void add_model_cells(const XModel* model, const float* origin, const float (*axis)[3], const float scale, const float size, std::vector<cell>& cells)
		{
			const auto lods = stage::xmodel::lod_meshes(model);
			if (lods.empty())
			{
				return;
			}

			const auto& [mesh, materials] = lods.front();
			for (auto i = 0u; i < materials.size(); i++)
			{
				if (is_decal(materials[i]))
				{
					add_cells(stage::xmodel_mesh::placed_triangles(mesh, i, origin, axis, scale), {}, size, indices.at(get_model_layer(materials[i])), cells);
				}
			}
		}

		void add_models_below(const GfxWorld* world, const float size, std::vector<cell>& cells) // the models that a projected decal covers
		{
			std::unordered_set<std::uint64_t> covered;
			for (const auto& [place, layer] : cells)
			{
				if (layers[layer].second < 0)
				{
					covered.insert(place);
				}
			}

			std::vector<cell> model_cells;
			for (auto i = 0u; world && i < world->dpvs.smodelCount; i++)
			{
				const auto& instance = world->dpvs.smodelDrawInsts[i];
				if (!instance.model || !instance.model->name)
				{
					continue;
				}

				model_cells.clear();
				add_model_cells(instance.model, instance.placement.origin, instance.placement.axis, instance.placement.scale, size, model_cells);
				std::ranges::copy_if(model_cells, std::back_inserter(cells), [&](const cell& entry) { return covered.contains(entry.first); });
			}
		}

		std::vector<const XModel*> find_models(const map_source& source)
		{
			auto models = source.models;
			for (auto i = 0u; source.gfx_world && i < source.gfx_world->dpvs.smodelCount; i++)
			{
				models.push_back(source.gfx_world->dpvs.smodelDrawInsts[i].model);
			}

			std::unordered_set<const XModel*> known;
			std::erase_if(models, [&](const XModel* model) { return !model || !model->name || !known.insert(model).second; });
			return models;
		}

		void find_layers(const std::vector<gfxworld::world_surface>& surfaces, const std::vector<const XModel*>& models)
		{
			using use = std::pair<decal_layer, std::optional<std::size_t>>; // layer, world surface
			std::vector<use> uses;
			for (std::size_t i = 0; i < surfaces.size(); i++)
			{
				if (is_decal(surfaces[i].source_material))
				{
					uses.emplace_back(decal_layer{surfaces[i].source_material, get_layer(surfaces[i])}, i);
				}
			}

			std::set<decal_layer> model_layers;
			for (const auto* model : models)
			{
				for (const auto* material : stage::xmodel::materials(model))
				{
					if (is_decal(material) && model_layers.insert(get_model_layer(material)).second)
					{
						uses.emplace_back(get_model_layer(material), std::nullopt);
					}
				}
			}

			std::ranges::stable_sort(uses, [](const use& a, const use& b)
			{
				const auto& [first, second] = std::tie(a.first, b.first);
				return first.second != second.second ? first.second > second.second : std::strcmp(first.first->name, second.first->name) < 0;
			});
			for (const auto& [layer, surface] : uses)
			{
				const auto index = static_cast<std::uint32_t>(layers.size());
				layers.emplace_back(layer);
				ranks.emplace(layer.second, 0);
				if (surface)
				{
					surface_indices.emplace(*surface, index);
				}
				else
				{
					indices.emplace(layer, index);
				}
			}

			auto rank = 0;
			for (auto& entry : ranks | std::views::values)
			{
				entry = rank++;
			}
		}

		int get_first_key(const int layer)
		{
			const auto count = static_cast<int>(keys.size());
			const auto used = static_cast<int>(ranks.size());
			const auto entry = ranks.lower_bound(layer); // an effect mark can have a lower layer than the map
			const auto rank = entry == ranks.end() ? used : entry->second;
			return std::min(used <= count ? rank : rank * count / used, count - 1);
		}

		std::vector<int> find_first_keys() // over the layers that overlap
		{
			const auto count = layers.size();
			std::vector<int> first(count, 0);
			for (std::size_t upper = 0; upper < count; upper++)
			{
				for (std::size_t lower = 0; lower < upper; lower++)
				{
					if (overlaps[lower * count + upper] > 0.0f)
					{
						first[upper] = std::max(first[upper], first[lower] + 1);
					}
				}
			}

			return first;
		}

		std::vector<int> find_last_keys() // under the layers that overlap
		{
			const auto count = layers.size();
			std::vector<int> last(count, static_cast<int>(keys.size()) - 1);
			for (auto lower = count; lower-- > 0;)
			{
				for (auto upper = lower + 1; upper < count; upper++)
				{
					if (overlaps[lower * count + upper] > 0.0f)
					{
						last[lower] = std::min(last[lower], last[upper] - 1);
					}
				}
			}

			return last;
		}

		std::pair<std::size_t, float> drop_small_overlaps() // until no pile is higher than the keys, returns their number and the largest area
		{
			struct edge
			{
				std::size_t lower, upper;
				float area;
			};

			const auto count = layers.size();
			std::vector<edge> edges;
			for (std::size_t lower = 0; lower < count; lower++)
			{
				for (auto upper = lower + 1; upper < count; upper++)
				{
					if (const auto area = overlaps[lower * count + upper]; area > 0.0f)
					{
						edges.push_back({lower, upper, area});
					}
				}
			}

			std::size_t dropped = 0;
			auto largest = 0.0f;
			for (;;)
			{
				std::vector<int> below(count, 0), above(count, 0);
				for (const auto& [lower, upper, area] : edges) // sorted by the lower layer
				{
					below[upper] = std::max(below[upper], below[lower] + 1);
				}

				for (const auto& [lower, upper, area] : edges | std::views::reverse)
				{
					above[lower] = std::max(above[lower], above[upper] + 1);
				}

				auto smallest = edges.end();
				for (auto entry = edges.begin(); entry != edges.end(); ++entry)
				{
					const auto is_too_high = below[entry->lower] + above[entry->upper] + 2 > static_cast<int>(keys.size());
					if (is_too_high && (smallest == edges.end() || entry->area < smallest->area))
					{
						smallest = entry;
					}
				}

				if (smallest == edges.end())
				{
					return {dropped, largest};
				}

				largest = std::max(largest, smallest->area);
				overlaps[smallest->lower * count + smallest->upper] = 0.0f;
				edges.erase(smallest);
				dropped++;
			}
		}

		std::unordered_map<const Material*, int> choose_keys(const std::vector<int>& first, const std::vector<int>& last) // that most surfaces of a material can have
		{
			struct votes
			{
				std::array<int, keys.size()> fitting{};
				int wanted{};
			};

			std::unordered_map<const Material*, votes> materials;
			for (std::size_t i = 0; i < layers.size(); i++)
			{
				auto& entry = materials[layers[i].first];
				entry.wanted = get_first_key(layers[i].second);
				for (auto key = first[i]; key <= last[i]; key++)
				{
					entry.fitting[key]++;
				}
			}

			std::unordered_map<const Material*, int> chosen;
			for (const auto& [material, entry] : materials)
			{
				auto best = entry.wanted;
				for (auto key = 0; key < static_cast<int>(keys.size()); key++)
				{
					const auto is_closer = std::abs(key - entry.wanted) < std::abs(best - entry.wanted);
					if (entry.fitting[key] > entry.fitting[best] || (entry.fitting[key] == entry.fitting[best] && is_closer))
					{
						best = key;
					}
				}

				chosen.emplace(material, best);
			}

			return chosen;
		}

		void assign_keys()
		{
			const auto count = layers.size();
			const auto last = find_last_keys();
			const auto chosen = choose_keys(find_first_keys(), last);
			for (std::size_t upper = 0; upper < count; upper++)
			{
				auto key = std::min(chosen.at(layers[upper].first), last[upper]);
				for (std::size_t lower = 0; lower < upper; lower++)
				{
					if (overlaps[lower * count + upper] > 0.0f)
					{
						key = std::max(key, layer_keys[lower] + 1);
					}
				}

				layer_keys.push_back(key);
			}
		}

		std::size_t name_materials(std::vector<gfxworld::world_surface>& surfaces)
		{
			std::map<std::string, std::map<int, std::size_t>> used;
			for (const auto& [i, index] : surface_indices)
			{
				used[surfaces[i].material][layer_keys[index]]++;
			}

			for (const auto& [name, counts] : used)
			{
				named_keys[name] = std::ranges::max_element(counts, {}, [](const auto& entry) { return entry.second; })->first;
			}

			const auto count = named_keys.size();
			for (const auto& [i, index] : surface_indices)
			{
				auto& material = surfaces[i].material;
				const auto key = layer_keys[index];
				if (key != named_keys.at(material))
				{
					material = std::format("{}_decal{}", material, key);
					named_keys[material] = key;
				}
			}

			return named_keys.size() - count;
		}
	}

	void build(const map_source& source, std::vector<gfxworld::world_surface>& surfaces)
	{
		clear();
		const auto models = find_models(source);
		find_layers(surfaces, models);
		overlaps.assign(layers.size() * layers.size(), 0.0f);

		constexpr auto world_cell_size = 8.0f;
		std::vector<cell> cells;
		for (const auto& [i, index] : surface_indices)
		{
			add_cells(get_triangles(surfaces[i]), get_alphas(surfaces[i]), world_cell_size, index, cells);
		}
		add_models_below(source.gfx_world, world_cell_size, cells);
		find_overlaps(cells, world_cell_size);

		for (const auto* model : models)
		{
			constexpr float origin[3]{};
			constexpr float axis[3][3]{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
			constexpr auto model_cell_size = 1.0f;
			cells.clear();
			add_model_cells(model, origin, axis, 1.0f, model_cell_size, cells);
			find_overlaps(cells, model_cell_size);
		}

		const auto [dropped, largest] = drop_small_overlaps();
		assign_keys();
		const auto added = name_materials(surfaces);
		ZONETOOL_INFO("Decals: %zu world surfaces and %zu model layers of %zu materials, %zi overlaps, %zu materials more for surfaces with another key",
			surface_indices.size(), indices.size(), static_cast<std::size_t>(std::ranges::count(decals | std::views::values, true)),
			std::ranges::count_if(overlaps, [](const float area) { return area > 0.0f; }), added);
		if (dropped)
		{
			ZONETOOL_WARNING("Decals: %zu overlaps of up to %.0f square units keep no order, H1 has %zu decal sort keys", dropped, largest, keys.size());
		}
	}

	std::uint8_t get_sort_key(const Material* asset, const std::string& name)
	{
		if (const auto named = named_keys.find(name); named != named_keys.end())
		{
			return keys[named->second];
		}

		const auto index = indices.find(get_model_layer(asset));
		return keys[index == indices.end() ? get_first_key(get_model_layer(asset).second) : layer_keys[index->second]];
	}

	void clear()
	{
		decals.clear();
		layers.clear();
		indices.clear();
		surface_indices.clear();
		overlaps.clear();
		ranks.clear();
		layer_keys.clear();
		named_keys.clear();
	}
}
