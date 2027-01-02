#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_decals.hpp"

#include "material.hpp"
#include "terrain_spline.hpp"

#include <DirectXPackedVector.h>

namespace zonetool::jup::converter::t10::terrain_decals
{
	using namespace terrain_surfaces;

	namespace
	{
		constexpr auto chunk_size = 4096.0f;
		constexpr auto max_surface_vertices = 0xF000u;

		using polygon = std::vector<corner>;

		std::vector<std::string> read_nodes(const StTerrain* asset)
		{
			std::vector<std::string> result;
			for (auto i = 0u; i < asset->materials.entryCount; i++)
			{
				const auto& data = asset->materials.entries[i].data;
				std::optional<std::string> bytes;
				if (data.data)
				{
					bytes.emplace(reinterpret_cast<const char*>(data.data), data.size);
				}
				else if (data.size)
				{
					bytes = zonetool::jup::xpak::read(data.size | static_cast<std::uint64_t>(data.flags) << 32);
				}

				if (bytes && bytes->size() >= sizeof(StTerrainDecalHeader))
				{
					result.push_back(std::move(*bytes));
				}
				else
				{
					ZONETOOL_WARNING("stterrain \"%016llX\": the decals of node %u are not on disk", asset->name.value, i);
				}
			}
			return result;
		}

		std::vector<polygon> make_quad(const StTerrainDecal& source)
		{
			constexpr std::array<std::array<float, 2>, 4> corners = {{{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};
			polygon result;
			for (const auto& [v, u] : corners)
			{
				auto& point = result.emplace_back();
				for (auto axis = 0u; axis < 2; axis++)
				{
					point.position[axis] = source.center[axis] + v * half_float::half_to_float(source.axes[0][axis]) + u * half_float::half_to_float(source.axes[1][axis]);
				}
				point.texture_coord = {(u + 1.0f) * 0.5f, (v + 1.0f) * 0.5f};
				point.opacity = 1.0f;
			}
			return {std::move(result)};
		}

		std::vector<decal> read_decals(const StTerrain* asset, const GfxWorld* world, const std::vector<std::string>& nodes)
		{
			std::vector<decal> result;
			for (const auto& node : nodes)
			{
				const auto& header = *reinterpret_cast<const StTerrainDecalHeader*>(node.data());
				const auto count = header.quadCount + header.splineCounts[0] + header.splineCounts[1];
				if (sizeof(header) + count * sizeof(StTerrainDecal) > node.size())
				{
					throw std::runtime_error("a terrain decal node is too small");
				}

				const auto* decals = reinterpret_cast<const StTerrainDecal*>(node.data() + sizeof(header));
				for (auto i = 0u; i < count; i++)
				{
					if (!decals[i].opacity || decals[i].material >= asset->materials.materialCount || !asset->materials.materials[decals[i].material])
					{
						continue;
					}

					auto polygons = i < header.quadCount ? make_quad(decals[i]) : terrain_spline::make_strip(world->smodels, decals[i].spline.splineIndex);
					result.push_back({&decals[i], static_cast<unsigned int>(result.size()), 0, std::move(polygons)});
				}
			}
			return result;
		}

		template <typename T>
		T* find_constant(const Material& material, const unsigned char slot)
		{
			for (auto i = 0u; i < material.unknown38Count; i++)
			{
				if ((material.unknown38[i] & 0xFF) == slot)
				{
					return reinterpret_cast<T*>(&material.constantTable[material.unknown38[i] >> 8]);
				}
			}
			return nullptr;
		}

		std::array<unsigned char, 3> get_tint(const StTerrainDecal& source, const Material& material)
		{
			std::array<unsigned char, 3> result = {source.tint[0], source.tint[1], source.tint[2]};
			const auto* color = find_constant<const MaterialLayerColorConstant>(material, 0xC);
			for (auto i = 0u; source.hasOverlayTint && color && i < result.size(); i++)
			{
				const auto tint = result[i] / 255.0f;
				const auto value = std::lerp(tint * 2.0f, 1.0f, color->averageColor[i] / 255.0f);
				result[i] = static_cast<unsigned char>(std::lround(std::min(value, 1.0f) * 255.0f));
			}
			return result;
		}

		void assign_materials(std::vector<decal>& decals, world_terrain& terrain)
		{
			std::map<std::tuple<unsigned char, unsigned int, std::array<unsigned char, 3>>, unsigned int> indices;
			for (const auto& entry : decals)
			{
				const auto* material = terrain.asset->materials.materials[entry.source->material];
				indices.try_emplace({material->sortKey, entry.source->material, get_tint(*entry.source, *material)}, 0u);
			}

			for (auto& [key, index] : indices)
			{
				const auto& [sort_key, material, tint] = key;
				index = static_cast<unsigned int>(terrain.decals.size());
				const auto text = std::format("terrain_{:016x}_decal_{}_{:02x}{:02x}{:02x}", bare_hash(terrain.asset->name.value), material, tint[0], tint[1], tint[2]);
				terrain.decals.push_back({terrain.asset->materials.materials[material], tint, bare_hash(zonetool::t10::xhash(text).value)});
			}

			for (auto& entry : decals)
			{
				const auto* material = terrain.asset->materials.materials[entry.source->material];
				entry.material = indices.at({material->sortKey, entry.source->material, get_tint(*entry.source, *material)});
			}
		}

		bool has_decal_offset(const MaterialTechniqueSet* techset)
		{
			const auto count = static_cast<std::size_t>(std::popcount(techset->techniqueMask.mask[0]) + std::popcount(techset->techniqueMask.mask[1]));
			return techset->maskedTechniques && std::any_of(techset->maskedTechniques, techset->maskedTechniques + count, [](const MaterialTechnique* technique)
			{
				return technique && (technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_OFFSET_MASK) == GFX_RASTERIZER_OFFSET_DECAL;
			});
		}

		const Material* find_decal_template(const world_terrain& terrain)
		{
			constexpr auto optional_layer_flags = MATERIAL_LAYER_HAS_HEIGHT | MATERIAL_LAYER_HAS_ALPHA | MATERIAL_LAYER_HAS_TINT_MASK | MATERIAL_LAYER_HAS_EMISSIVE
				| MATERIAL_LAYER_HAS_UNKNOWN38 | MATERIAL_LAYER_BLEND_MODES | MATERIAL_LAYER_USE_SECONDARY_UV | MATERIAL_LAYER_ALPHA_TEST;
			std::map<std::uint64_t, std::vector<const Material*>> techsets;
			for (auto i = terrain.first_material; i < terrain.world->surfaces.materialCount; i++)
			{
				const auto* material = terrain.world->surfaces.materials[i];
				if (!material || !material->techniqueSet || !material->constantTable || material->cameraRegion != CAMERA_REGION_LIT_OPAQUE
					|| !(material->unknown10 & MATERIAL_UNKNOWN10_WORLD) || !(material->unknown10 & MATERIAL_UNKNOWN10_VERTEX_BLEND)
					|| count_material_layers(material) != 1 || !has_decal_offset(material->techniqueSet))
				{
					continue;
				}

				const auto* layer = find_constant<const MaterialLayerFlagsConstant>(*material, 0);
				if (layer && (layer->flags & MATERIAL_LAYER_HAS_MASK) && !(layer->flags & optional_layer_flags))
				{
					techsets[material->techniqueSet->name.value].push_back(material);
				}
			}

			const auto best = std::ranges::max_element(techsets, {}, [](const auto& entry) { return entry.second.size(); });
			return best != techsets.end() ? best->second.front() : nullptr;
		}

		polygon clip(const polygon& source, const std::array<float, 2>& first, const std::array<float, 2>& second, const float side)
		{
			const auto get_distance = [&](const corner& point)
			{
				return side * ((second[0] - first[0]) * (point.position[1] - first[1]) - (second[1] - first[1]) * (point.position[0] - first[0]));
			};

			polygon result;
			for (auto i = 0u; i < source.size(); i++)
			{
				const auto& current = source[i];
				const auto& next = source[(i + 1) % source.size()];
				const auto distance = get_distance(current), next_distance = get_distance(next);
				if (distance >= 0.0f)
				{
					result.push_back(current);
				}

				if ((distance > 0.0f && next_distance < 0.0f) || (distance < 0.0f && next_distance > 0.0f))
				{
					const auto fraction = distance / (distance - next_distance);
					auto& point = result.emplace_back();
					for (auto axis = 0u; axis < 2; axis++)
					{
						point.position[axis] = std::lerp(current.position[axis], next.position[axis], fraction);
						point.texture_coord[axis] = std::lerp(current.texture_coord[axis], next.texture_coord[axis], fraction);
					}
					point.opacity = std::lerp(current.opacity, next.opacity, fraction);
				}
			}
			return result;
		}

		float get_area(const polygon& source)
		{
			auto result = 0.0f;
			for (auto i = 1u; i + 1 < source.size(); i++)
			{
				result += (source[i].position[0] - source[0].position[0]) * (source[i + 1].position[1] - source[0].position[1])
					- (source[i].position[1] - source[0].position[1]) * (source[i + 1].position[0] - source[0].position[0]);
			}
			return result * 0.5f;
		}

		std::optional<texture_axes> get_texture_axes(const polygon& source)
		{
			const auto& [first, second, third] = std::tie(source[0], source[1], source[2]);
			const std::array<float, 2> left = {second.texture_coord[0] - first.texture_coord[0], second.texture_coord[1] - first.texture_coord[1]};
			const std::array<float, 2> right = {third.texture_coord[0] - first.texture_coord[0], third.texture_coord[1] - first.texture_coord[1]};
			const auto scale = left[0] * right[1] - left[1] * right[0];
			if (scale == 0.0f)
			{
				return {};
			}

			texture_axes result{};
			for (auto axis = 0u; axis < 2; axis++)
			{
				const auto left_edge = second.position[axis] - first.position[axis], right_edge = third.position[axis] - first.position[axis];
				result.u[axis] = (left_edge * right[1] - right_edge * left[1]) / scale;
				result.v[axis] = (right_edge * left[0] - left_edge * right[0]) / scale;
			}
			return dot(result.u, result.u) > 0.0f && dot(result.v, result.v) > 0.0f ? std::optional(result) : std::nullopt;
		}

		class decal_builder : public mesh_builder
		{
		public:
			decal_builder(const unsigned int blend, const vec3& origin)
			{
				this->result_.blend = blend;
				this->result_.layer_count = 1;
				this->result_.origin = origin;
			}

			void start_decal()
			{
				this->vertices_.clear();
			}

			bool is_full() const
			{
				return this->result_.positions.size() > max_surface_vertices || this->result_.triangle_count > max_surface_vertices;
			}

			void add_polygon(const ground& source, const lightmap_layout& layout, const polygon& outline, const float opacity)
			{
				const auto axes = get_texture_axes(outline);
				if (!axes)
				{
					return;
				}

				const auto find_cell = [&](const unsigned int axis, const float value)
				{
					const auto start = axis ? source.top() : source.left();
					return std::clamp(std::floor((value - start) / source.surface->texelSize), -1.0f, static_cast<float>(source.cell_count));
				};
				std::array<std::ptrdiff_t, 2> minimum{}, maximum{};
				for (auto axis = 0u; axis < 2; axis++)
				{
					const auto [low, high] = std::ranges::minmax(outline | std::views::transform([&](const corner& point) { return point.position[axis]; }));
					minimum[axis] = std::max<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(find_cell(axis, low)), 0);
					maximum[axis] = std::min<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(find_cell(axis, high)), static_cast<std::ptrdiff_t>(source.cell_count) - 1);
				}

				for (auto y = minimum[1]; y <= maximum[1]; y++)
				{
					for (auto x = minimum[0]; x <= maximum[0]; x++)
					{
						if (!source.is_solid(x, y))
						{
							continue;
						}

						const auto size = static_cast<std::ptrdiff_t>(source.blocks[y * source.cell_count + x]);
						const auto left = x / size * size, top = y / size * size;
						if (x != std::max(left, minimum[0]) || y != std::max(top, minimum[1]))
						{
							continue;
						}

						for (const auto& triangle : source.find_triangles(static_cast<unsigned int>(left), static_cast<unsigned int>(top)))
						{
							this->add_part(source, layout, outline, triangle, *axes, opacity);
						}
					}
				}
			}

		private:
			using vertex_key = std::array<long, 4>;

			std::map<vertex_key, unsigned short> vertices_;

			void add_part(const ground& source, const lightmap_layout& layout, const polygon& outline, const std::array<half_cell, 3>& triangle, const texture_axes& axes,
				const float opacity)
			{
				constexpr auto minimum_area = 0.01f;
				const auto texel_size = source.surface->texelSize;
				std::array<vec3, 3> points{};
				for (auto i = 0u; i < points.size(); i++)
				{
					const auto& [x, y] = triangle[i];
					points[i] = {source.left() + x * 0.5f * texel_size, source.top() + y * 0.5f * texel_size,
						(source.height(x / 2, y / 2) + source.height((x + 1) / 2, (y + 1) / 2)) * 0.5f};
				}

				auto part = outline;
				for (auto i = 0u; i < points.size() && part.size() >= 3; i++)
				{
					const auto& next = points[(i + 1) % points.size()];
					part = clip(part, {points[i][0], points[i][1]}, {next[0], next[1]}, -1.0f); // the ground winds clockwise
				}

				const auto area = part.size() >= 3 ? get_area(part) : 0.0f;
				if (std::abs(area) < minimum_area)
				{
					return;
				}

				if (area > 0.0f)
				{
					std::ranges::reverse(part);
				}

				const auto plane = cross({points[2][0] - points[0][0], points[2][1] - points[0][1], points[2][2] - points[0][2]},
					{points[1][0] - points[0][0], points[1][1] - points[0][1], points[1][2] - points[0][2]});
				this->reserve(part.size() - 2, part.size());
				std::vector<unsigned short> vertices;
				for (const auto& point : part)
				{
					const auto& [x, y] = point.position;
					const auto column = (x - source.left()) / texel_size, row = (y - source.top()) / texel_size;
					const auto normal = get_smooth_normal(source, column, row);
					const auto alpha = static_cast<unsigned int>(std::lround(std::clamp(point.opacity * opacity, 0.0f, 1.0f) * 255.0f));
					const vertex_key key = {std::lround(x * 32.0f), std::lround(y * 32.0f), std::lround(point.texture_coord[0] * 2048.0f),
						std::lround(point.texture_coord[1] * 2048.0f)};
					const auto [entry, is_new] = this->vertices_.try_emplace(key, static_cast<unsigned short>(this->result_.positions.size()));
					if (is_new)
					{
						this->add_vertex({
							.position = {x, y, points[0][2] - (plane[0] * (x - points[0][0]) + plane[1] * (y - points[0][1])) / plane[2]},
							.tangent_frame = pack_tangent_frame(normal, normalize(axes.u), axes.v),
							.color = 0xFFFFFF00u | alpha,
							.lightmap_coord = get_lightmap_coord(source, layout, column, row),
						});
						this->result_.texture_coords.push_back(point.texture_coord);
					}
					vertices.push_back(entry->second);
				}

				for (auto i = 1u; i + 1 < vertices.size(); i++)
				{
					if (vertices[0] != vertices[i] && vertices[i] != vertices[i + 1] && vertices[0] != vertices[i + 1])
					{
						this->add_indices({vertices[0], vertices[i], vertices[i + 1]});
					}
				}
			}

			static vec3 get_smooth_normal(const ground& source, const float column, const float row)
			{
				const auto x = static_cast<std::ptrdiff_t>(column), y = static_cast<std::ptrdiff_t>(row);
				vec3 result{};
				for (auto i = 0; i < 4; i++)
				{
					const auto weight = (i & 1 ? column - x : 1.0f - column + x) * (i & 2 ? row - y : 1.0f - row + y);
					const auto normal = get_normal(source, std::min<std::ptrdiff_t>(x + (i & 1), source.cell_count), std::min<std::ptrdiff_t>(y + (i >> 1), source.cell_count));
					for (auto axis = 0u; axis < 3; axis++)
					{
						result[axis] += normal[axis] * weight;
					}
				}
				return normalize(result);
			}
		};

		void build_surfaces(const std::vector<decal>& decals, const std::vector<ground>& grounds, world_terrain& terrain)
		{
			std::map<std::tuple<unsigned int, int, int>, std::vector<const decal*>> groups;
			for (const auto& entry : decals)
			{
				groups[{entry.material, static_cast<int>(std::floor(entry.source->center[0] / chunk_size)), static_cast<int>(std::floor(entry.source->center[1] / chunk_size))}]
					.push_back(&entry);
			}

			for (const auto& [key, members] : groups)
			{
				const auto& [material, chunk_x, chunk_y] = key;
				const vec3 origin = {(chunk_x - 0.25f) * chunk_size, (chunk_y - 0.25f) * chunk_size, std::floor(terrain.asset->minHeight) - 1.0f};
				const auto blend = static_cast<unsigned int>(terrain.blends.size()) + material;
				decal_builder builder(blend, origin);
				const auto finish = [&]
				{
					builder.finish_cluster();
					if (auto surface = builder.finish(); surface.triangle_count)
					{
						terrain.surfaces.push_back(std::move(surface));
					}
					builder = decal_builder(blend, origin);
				};

				for (const auto* member : members)
				{
					builder.start_decal();
					for (const auto& polygon : member->polygons)
					{
						for (const auto& ground : grounds)
						{
							builder.add_polygon(ground, terrain.lightmap, polygon, member->source->opacity / 255.0f);
						}

						if (builder.is_full())
						{
							finish();
						}
					}
				}
				finish();
			}
		}
	}

	void build(const std::vector<ground>& grounds, world_terrain& terrain)
	{
		if (!terrain.asset->materials.materialCount || !terrain.asset->materials.entryCount)
		{
			return;
		}

		if (!find_decal_template(terrain))
		{
			ZONETOOL_WARNING("stterrain \"%016llX\": the decals are not converted, the world has no decal material with a mask", terrain.asset->name.value);
			return;
		}

		const auto nodes = read_nodes(terrain.asset);
		auto decals = read_decals(terrain.asset, terrain.world, nodes);
		assign_materials(decals, terrain);
		const auto first = terrain.surfaces.size();
		build_surfaces(decals, grounds, terrain);

		const auto triangle_count = std::accumulate(terrain.surfaces.begin() + first, terrain.surfaces.end(), std::size_t{},
			[](const std::size_t total, const surface& entry) { return total + entry.triangle_count; });
		ZONETOOL_INFO("stterrain \"%016llX\": %zu decals with %zu materials, %zu surfaces and %zu triangles", terrain.asset->name.value, decals.size(), terrain.decals.size(),
			terrain.surfaces.size() - first, triangle_count);
	}

	void dump_materials(const world_terrain& terrain)
	{
		if (terrain.decals.empty())
		{
			return;
		}

		utils::memory::allocator allocator;
		const auto* source = find_decal_template(terrain);
		for (const auto& entry : terrain.decals)
		{
			auto material = *source;
			material.name.value = entry.name;
			material.sortKey = entry.source->sortKey;
			material.contents = entry.source->contents;
			material.surfaceFlags = entry.source->surfaceFlags;
			material.textureCount = source->unknown18Count;
			material.constantCount = source->unknown38Count;
			material.unknown28 = allocator.allocate_array<unsigned short>(source->unknown18Count);
			material.textureTable = allocator.allocate_array<GfxImage*>(source->unknown18Count);
			material.unknown38 = allocator.allocate_array<unsigned short>(source->unknown38Count);
			material.constantTable = allocator.allocate_array<vec4_t>(source->unknown38Count);

			auto layer_flags = 0u;
			for (auto i = 0u; i < source->unknown18Count; i++)
			{
				const auto slot = static_cast<unsigned char>(source->unknown28[i] & 0xFF);
				material.unknown28[i] = static_cast<unsigned short>(i << 8 | slot);
				material.textureTable[i] = source->textureTable[source->unknown28[i] >> 8];
				for (auto j = 0u; (slot == 0 || slot == 4 || slot == 0xC) && j < entry.source->unknown18Count; j++)
				{
					if ((entry.source->unknown28[j] & 0xFF) == slot)
					{
						material.textureTable[i] = entry.source->textureTable[entry.source->unknown28[j] >> 8];
						layer_flags |= slot == 0 ? MATERIAL_LAYER_HAS_COLOR : slot == 4 ? MATERIAL_LAYER_HAS_NORMAL : MATERIAL_LAYER_HAS_MASK;
					}
				}
			}

			for (auto i = 0u; i < source->unknown38Count; i++)
			{
				const auto slot = static_cast<unsigned char>(source->unknown38[i] & 0xFF);
				material.unknown38[i] = static_cast<unsigned short>(i << 8 | slot);
				const auto* constant = slot == 4 || slot == 8 || slot == 0xC ? find_constant<const vec4_t>(*entry.source, slot) : nullptr;
				std::memcpy(material.constantTable[i], constant ? constant : &source->constantTable[source->unknown38[i] >> 8], sizeof(vec4_t));
			}

			auto* layer = find_constant<MaterialLayerFlagsConstant>(material, 0);
			layer->flags = (layer->flags & ~(MATERIAL_LAYER_HAS_COLOR | MATERIAL_LAYER_HAS_NORMAL | MATERIAL_LAYER_HAS_MASK)) | layer_flags;
			DirectX::PackedVector::XMStoreFloat3PK(reinterpret_cast<DirectX::PackedVector::XMFLOAT3PK*>(&layer->uvScale), DirectX::XMVectorSet(1.0f, 1.0f, 0.0f, 0.0f));
			if (auto* color = find_constant<MaterialLayerColorConstant>(material, 0xC))
			{
				std::ranges::transform(entry.tint, color->tint, color->tint, [](const unsigned char tint, const unsigned char value)
				{
					return static_cast<unsigned char>(tint * value / 255);
				});
			}
			material::dump(&material);
		}
	}
}
