#include <std_include.hpp>

#include "map.hpp"
#include "material.hpp"
#include "xmodel.hpp"
#include "xsurface.hpp"
#include "gfxworld/world_tree.hpp"

#include <h1/assets/gfxworld.hpp>
#include <utils/umbra/tome.hpp>

namespace zonetool::iw8::converter::h1::map
{
	namespace
	{
		namespace target = zonetool::h1;
		namespace umbra = utils::umbra;

		constexpr auto max_index = std::numeric_limits<unsigned short>::max();

		struct world_surface
		{
			std::string material;
			unsigned int brush_model{};
			bool casts_shadow{};
			std::vector<target::GfxWorldVertex> vertices;
			std::vector<unsigned short> indices;
			target::Bounds bounds{};
		};

		struct placed_model
		{
			const XModel* model;
			target::GfxPackedPlacement placement;
			target::Bounds bounds;
		};

		template <typename T>
		T read_at(const char* data, const std::size_t offset)
		{
			T value;
			std::memcpy(&value, data + offset, sizeof(T));
			return value;
		}

		template <typename T>
		T* copy_array(const std::vector<T>& values, utils::memory::allocator& allocator)
		{
			auto* result = values.empty() ? nullptr : allocator.allocate_array<T>(values.size());
			std::ranges::copy(values, result);
			return result;
		}

		target::Bounds make_bounds(const std::array<float, 3>& mins, const std::array<float, 3>& maxs)
		{
			target::Bounds result{};
			for (auto axis = 0; axis < 3; axis++)
			{
				result.midPoint[axis] = (mins[axis] + maxs[axis]) * 0.5f;
				result.halfSize[axis] = (maxs[axis] - mins[axis]) * 0.5f;
			}

			return result;
		}

		target::Bounds get_bounds(const std::vector<target::GfxWorldVertex>& vertices)
		{
			std::array<float, 3> mins{FLT_MAX, FLT_MAX, FLT_MAX}, maxs{-FLT_MAX, -FLT_MAX, -FLT_MAX};
			for (const auto& vertex : vertices)
			{
				for (auto axis = 0; axis < 3; axis++)
				{
					mins[axis] = std::min(mins[axis], vertex.xyz[axis]);
					maxs[axis] = std::max(maxs[axis], vertex.xyz[axis]);
				}
			}

			return make_bounds(mins, maxs);
		}

		target::GfxWorldVertex convert_vertex(const GfxWorldDrawVerts& verts, const GfxWorldSurfData& data, const unsigned int index)
		{
			target::GfxWorldVertex vertex{};
			const auto xyz = read_at<std::array<float, 3>>(verts.posData, data.xyzOffset + 12 * index);
			std::memcpy(vertex.xyz, xyz.data(), sizeof(vertex.xyz));

			const auto frame = xsurface::unpack_tangent_frame(read_at<std::uint32_t>(verts.auxData, data.tangentFrameOffset + 4 * index));
			vertex.binormalSign = frame.binormal_sign;
			vertex.normal.packed = xsurface::pack_unit_vec(frame.normal, 3);
			vertex.tangent.packed = xsurface::pack_unit_vec(frame.tangent, frame.binormal_sign < 0.0f ? 3 : 0);
			vertex.color.packed = data.colorOffset ? read_at<std::uint32_t>(verts.auxData, data.colorOffset + 4 * index) : 0xFFFFFFFF;

			const auto texcoord = read_at<std::array<float, 2>>(verts.auxData, data.texCoordOffset + 8 * data.layerCount * index);
			std::memcpy(vertex.texCoord, texcoord.data(), sizeof(vertex.texCoord));
			if (data.lmapCoordOffset)
			{
				const auto lightmap = read_at<std::array<float, 2>>(verts.auxData, data.lmapCoordOffset + 8 * index);
				std::memcpy(vertex.lmapCoord, lightmap.data(), sizeof(vertex.lmapCoord));
			}

			return vertex;
		}

		class world_builder
		{
		public:
			explicit world_builder(const source& map)
				: map_(map), source_(map.gfx_world), world_(this->allocator_.allocate<target::GfxWorld>())
			{
			}

			void run()
			{
				this->check_transient_zones();
				this->set_info();
				this->read_surfaces();
				this->read_models();
				this->set_neutral_light();
				this->write_surfaces();
				this->write_models();
				this->write_brush_models();
				this->write_cells();
				this->write_runtime_data();
				this->build_umbra_tome();
				target::gfx_world::dump(this->world_);
				add_csv_row("gfx_map", this->world_->name);
			}

		private:
			const source& map_;
			const GfxWorld* source_;
			utils::memory::allocator allocator_;
			target::GfxWorld* world_;
			std::vector<world_surface> surfaces_;
			std::vector<placed_model> models_;

			unsigned int* allocate(const std::size_t count)
			{
				return this->allocator_.allocate_array<unsigned int>(count);
			}

			target::GfxImage* make_image(const char* name)
			{
				auto* image = this->allocator_.allocate<target::GfxImage>();
				image->name = this->allocator_.duplicate_string(name);
				add_csv_row("image", name, true);
				return image;
			}

			void check_transient_zones() const
			{
				const auto& draw = this->source_->draw;
				const std::span zones(draw.transientZones, draw.transientZoneCount);
				if (zones.empty() || std::ranges::any_of(zones, [](const auto* zone) { return !zone || !zone->drawVerts.posData; }))
				{
					throw std::runtime_error("the geometry zones are not loaded");
				}
			}

			void set_info()
			{
				auto* world = this->world_;
				world->name = this->allocator_.duplicate_string(get_bsp_name());
				world->baseName = this->allocator_.duplicate_string(get_name());
				world->sortKeyLitDecal = 7;
				world->sortKeyEffectDecal = 43;
				world->sortKeyTopDecal = 17;
				world->sortKeyEffectAuto = 53;
				world->sortKeyDistortion = 48;
				world->sortKeyHair = 18;
				world->sortKeyEffectBlend = 33;
				world->bounds = std::bit_cast<target::Bounds>(this->source_->bounds);
				world->checksum = this->source_->checksum;
				world->fogTypesAllowed = target::FOG_NORMAL | target::FOG_DFOG;
				world->lastSunPrimaryLightIndex = sun_light;
				world->primaryLightCount = 2;
				world->primaryLightEnvCount = 3;
				world->nodeCount = 1; // one cell, no planes (0x1405B6F90)
				world->dpvsPlanes.cellCount = 1;
				world->dpvsPlanes.nodes = this->allocator_.allocate<unsigned short>();
				*world->dpvsPlanes.nodes = 1;
			}

			unsigned int find_brush_model(const unsigned int surface) const
			{
				for (auto i = 1; i < this->source_->modelCount; i++)
				{
					const auto& model = this->source_->models[i];
					if (surface >= model.startSurfIndex && surface < model.startSurfIndex + model.surfaceCount)
					{
						return static_cast<unsigned int>(i);
					}
				}

				return 0;
			}

			void read_surfaces()
			{
				const auto& source = this->source_->surfaces;
				std::map<std::string, unsigned int> failed;
				for (auto i = 0u; i < source.count; i++)
				{
					const auto& surface = source.surfaces[i];
					if (!surface.material || !surface.tris.triCount)
					{
						continue;
					}

					if (!material::dump(surface.material))
					{
						failed[surface.material->name]++;
						continue;
					}

					const auto& data = source.surfData[surface.surfDataIndex];
					const auto& verts = this->source_->draw.transientZones[data.transientZone]->drawVerts;
					const auto* indices = this->source_->draw.transientZones[surface.transientZone]->drawVerts.indices + surface.tris.baseIndex;

					world_surface result{};
					result.material = surface.material->name;
					result.brush_model = this->find_brush_model(i);
					result.casts_shadow = (surface.flags & 1) != 0; // GFX_SURFACE_CASTS_SUN_SHADOW
					std::unordered_map<unsigned short, unsigned short> new_index;
					for (auto j = 0u; j < surface.tris.triCount * 3u; j++)
					{
						const auto [entry, inserted] = new_index.try_emplace(indices[j], static_cast<unsigned short>(result.vertices.size()));
						if (inserted)
						{
							result.vertices.push_back(convert_vertex(verts, data, indices[j]));
						}
						result.indices.push_back(entry->second);
					}

					result.bounds = get_bounds(result.vertices);
					this->surfaces_.push_back(std::move(result));
				}

				auto lost = 0u;
				for (const auto& [name, count] : failed)
				{
					lost += count;
				}

				for (const auto& [name, count] : failed)
				{
					ZONETOOL_WARNING("World material \"%s\" of %u surfaces is not converted", name.data(), count);
				}
				ZONETOOL_INFO("World surfaces: %zu of %u, %u left out with %zu materials that are not converted", this->surfaces_.size(), source.count, lost, failed.size());
			}

			static target::GfxPackedPlacement convert_placement(const GfxSModelInstanceData& instance)
			{
				std::array<float, 4> q{};
				for (auto i = 0; i < 4; i++)
				{
					q[i] = static_cast<float>(instance.orientation[i]) / 65535.0f * 2.0f - 1.0f;
				}

				const auto [x, y, z, w] = q;
				const float axis[3][3]
				{
					{1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + w * z), 2.0f * (x * z - w * y)},
					{2.0f * (x * y - w * z), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + w * x)},
					{2.0f * (x * z + w * y), 2.0f * (y * z - w * x), 1.0f - 2.0f * (x * x + y * y)},
				};

				target::GfxPackedPlacement placement{};
				for (auto i = 0; i < 3; i++)
				{
					placement.origin[i] = static_cast<float>(instance.translation[i]) / 4096.0f;
				}

				std::memcpy(placement.axis, axis, sizeof(axis));
				placement.scale = instance.scale;
				return placement;
			}

			static target::Bounds transform_bounds(const Bounds& bounds, const target::GfxPackedPlacement& placement)
			{
				target::Bounds result{};
				for (auto i = 0; i < 3; i++)
				{
					result.midPoint[i] = placement.origin[i];
					for (auto j = 0; j < 3; j++)
					{
						result.midPoint[i] += placement.axis[j][i] * bounds.midPoint[j] * placement.scale;
						result.halfSize[i] += std::abs(placement.axis[j][i]) * bounds.halfSize[j] * placement.scale;
					}
				}

				return result;
			}

			void read_models()
			{
				const auto& source = this->source_->smodels;
				auto lost = 0u;
				for (auto i = 0u; i < source.collectionCount; i++)
				{
					const auto& collection = source.collections[i];
					const auto* handle = source.models[collection.smodelIndex].model;
					const auto* model = handle ? static_cast<const XModel*>(db_find_asset(ASSET_TYPE_XMODEL, handle->name)) : nullptr;
					if (!model || !xmodel::dump(model))
					{
						lost += collection.instanceCount;
						continue;
					}

					for (auto j = 0u; j < collection.instanceCount; j++)
					{
						const auto placement = convert_placement(source.smodelInstanceData[collection.firstInstance + j]);
						this->models_.push_back({model, placement, transform_bounds(model->bounds, placement)});
					}
				}

				std::ranges::stable_sort(this->models_, [](const placed_model& a, const placed_model& b) // H1 draws and lights them in this order (0x14062C720)
				{
					return a.model->radius != b.model->radius ? a.model->radius > b.model->radius : std::string_view(a.model->name) < b.model->name;
				});
				if (this->models_.size() > max_index)
				{
					throw std::runtime_error(std::format("{} static models, H1 allows {}", this->models_.size(), max_index));
				}

				ZONETOOL_INFO("Static models: %zu placed, %u left out", this->models_.size(), lost);
			}

			void set_neutral_light() // TODO: convert the lightmaps, the probes and the light grid
			{
				auto& draw = this->world_->draw;
				draw.lightmapCount = 1;
				draw.lightmaps = this->allocator_.allocate<target::GfxLightmapArray>();
				draw.lightmaps->primary = this->make_image("$white");
				draw.lightmaps->secondary = this->make_image("$gray");
				draw.lightmapPrimaryTextures = this->allocator_.allocate<target::GfxRawTexture>();
				draw.lightmapSecondaryTextures = this->allocator_.allocate<target::GfxRawTexture>();

				draw.reflectionProbeCount = 1;
				draw.reflectionProbes = this->allocator_.allocate<target::GfxImage*>();
				*draw.reflectionProbes = this->make_image("$black");
				draw.reflectionProbeTextures = this->allocator_.allocate<target::GfxRawTexture>();
				draw.reflectionProbeOrigins = this->allocator_.allocate<target::GfxReflectionProbe>();
				std::memcpy(draw.reflectionProbeOrigins->origin, this->world_->bounds.midPoint, sizeof(vec3_t));

				auto& grid = this->world_->lightGrid;
				constexpr unsigned short neutral_color[3]{0x4173, 0x41FE, 0x426E};
				for (auto i = 0u; i < std::size(grid.defaultLightGridColors.rgb); i++)
				{
					std::memcpy(grid.skyLightGridColors.rgb[i], neutral_color, sizeof(neutral_color));
					std::memcpy(grid.defaultLightGridColors.rgb[i], neutral_color, sizeof(neutral_color));
				}

				grid.stageCount = 1;
				grid.stageLightingContrastGain = this->allocator_.allocate<float>();
				*grid.stageLightingContrastGain = 0.3f;
				grid.lastSunPrimaryLightIndex = sun_light;
				for (auto& tree : grid.tree) // no point is inside
				{
					std::ranges::fill(tree.coordMinGridSpace, 0x10000);
					std::ranges::fill(tree.coordMaxGridSpace, 0);
				}
			}

			static float get_max_edge_length(const world_surface& surface)
			{
				auto result = 0.0f;
				for (auto i = 0u; i < surface.indices.size(); i++)
				{
					const auto& a = surface.vertices[surface.indices[i]].xyz;
					const auto& b = surface.vertices[surface.indices[i % 3 == 2 ? i - 2 : i + 1]].xyz;
					result = std::max(result, std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
				}

				return result;
			}

			void write_surfaces()
			{
				std::ranges::stable_sort(this->surfaces_, [](const world_surface& a, const world_surface& b)
				{
					return a.brush_model != b.brush_model ? a.brush_model < b.brush_model : !a.brush_model && a.material < b.material;
				});
				if (this->surfaces_.size() > max_index)
				{
					throw std::runtime_error(std::format("{} surfaces, H1 allows {}", this->surfaces_.size(), max_index));
				}

				auto& dpvs = this->world_->dpvs;
				this->world_->surfaceCount = static_cast<unsigned int>(this->surfaces_.size());
				dpvs.staticSurfaceCount = static_cast<unsigned int>(std::ranges::count(this->surfaces_, 0u, &world_surface::brush_model));
				dpvs.litOpaqueSurfsEnd = dpvs.staticSurfaceCount; // buildzone sorts the draw ranges by sort key
				for (auto* range : {&dpvs.unkSurfsBegin, &dpvs.litDecalSurfsBegin, &dpvs.litTransSurfsBegin, &dpvs.shadowCasterSurfsBegin, &dpvs.emissiveSurfsBegin})
				{
					range[0] = dpvs.staticSurfaceCount;
					range[1] = dpvs.staticSurfaceCount;
				}

				dpvs.surfaces = this->allocator_.allocate_array<target::GfxSurface>(this->surfaces_.size());
				dpvs.surfacesBounds = this->allocator_.allocate_array<target::GfxSurfaceBounds>(this->surfaces_.size());
				std::unordered_map<std::string, target::Material*> materials;
				std::vector<target::GfxWorldVertex> vertices;
				std::vector<unsigned short> indices;
				for (auto i = 0u; i < this->surfaces_.size(); i++)
				{
					const auto& source = this->surfaces_[i];
					auto& material = materials[source.material];
					if (!material)
					{
						material = this->allocator_.allocate<target::Material>();
						material->name = this->allocator_.duplicate_string(source.material);
					}

					auto& surface = dpvs.surfaces[i];
					surface.material = material;
					surface.tris.firstVertex = static_cast<unsigned int>(vertices.size());
					surface.tris.vertexCount = static_cast<unsigned short>(source.vertices.size());
					surface.tris.triCount = static_cast<unsigned short>(source.indices.size() / 3);
					surface.tris.baseIndex = static_cast<unsigned int>(indices.size());
					surface.tris.maxEdgeLength = get_max_edge_length(source);
					surface.tris.unk = -1;
					surface.laf.fields.primaryLightEnvIndex = sun_light;
					surface.laf.fields.flags = source.casts_shadow ? target::GFX_SURFACE_CASTS_SUN_SHADOW | target::GFX_SURFACE_SUN_SHADOW_OPT_PARTITION_0 : 0;
					vertices.insert(vertices.end(), source.vertices.begin(), source.vertices.end());
					indices.insert(indices.end(), source.indices.begin(), source.indices.end());

					auto& bounds = dpvs.surfacesBounds[i];
					bounds.bounds = source.bounds;
					bounds.mipRadius = static_cast<unsigned short>(std::min(std::ceil(std::hypot(source.bounds.halfSize[0], source.bounds.halfSize[1], source.bounds.halfSize[2])), 65535.0f));
					bounds.invHighMipRadius[0] = 255;
				}

				auto& draw = this->world_->draw;
				draw.vertexCount = static_cast<unsigned int>(vertices.size());
				draw.vd.vertices = copy_array(vertices, this->allocator_);
				draw.indexCount = static_cast<unsigned int>(indices.size());
				draw.indices = copy_array(indices, this->allocator_);
				ZONETOOL_INFO("World geometry: %zu surfaces, %u vertices, %u indices", this->surfaces_.size(), draw.vertexCount, draw.indexCount);
			}

			void write_models()
			{
				auto& dpvs = this->world_->dpvs;
				dpvs.smodelCount = static_cast<unsigned int>(this->models_.size());
				dpvs.smodelInsts = this->allocator_.allocate_array<target::GfxStaticModelInst>(dpvs.smodelCount);
				dpvs.smodelDrawInsts = this->allocator_.allocate_array<target::GfxStaticModelDrawInst>(dpvs.smodelCount);
				dpvs.smodelLightingInsts = this->allocator_.allocate_array<target::GfxStaticModelLighting>(dpvs.smodelCount);
				std::unordered_map<const XModel*, target::XModel*> models;
				for (auto i = 0u; i < dpvs.smodelCount; i++)
				{
					const auto& source = this->models_[i];
					auto& model = models[source.model];
					if (!model)
					{
						model = this->allocator_.allocate<target::XModel>();
						model->name = source.model->name;
					}

					dpvs.smodelInsts[i].bounds = source.bounds;
					std::memcpy(dpvs.smodelInsts[i].lightingOrigin, source.bounds.midPoint, sizeof(vec3_t));

					auto& inst = dpvs.smodelDrawInsts[i];
					inst.model = model;
					inst.placement = source.placement;
					inst.flags = target::STATIC_MODEL_FLAG_SCALE_6 | target::STATIC_MODEL_FLAG_LIGHTGRID_LIGHTING; // lod scale 1
					inst.staticModelId = static_cast<unsigned short>(i);
					inst.primaryLightEnvIndex = sun_light;
					inst.sunShadowFlags = 1;
				}
			}

			void write_brush_models()
			{
				auto* world = this->world_;
				const auto collision_count = this->map_.map_ents ? static_cast<int>(this->map_.map_ents->numSubModels) : 0;
				world->modelCount = std::max(this->source_->modelCount, collision_count);
				world->models = this->allocator_.allocate_array<target::GfxBrushModel>(world->modelCount);
				for (auto i = 0; i < world->modelCount; i++)
				{
					auto& model = world->models[i];
					model.writable.quat[3] = 1.0f;
					model.mdaoVolumeIndex = -1;
					if (i < this->source_->modelCount)
					{
						model.bounds = std::bit_cast<target::Bounds>(this->source_->models[i].bounds);
						model.writable.bounds = model.bounds;
						model.radius = this->source_->models[i].radius;
					}
				}

				for (auto i = 0u; i < this->surfaces_.size(); i++)
				{
					auto& model = world->models[this->surfaces_[i].brush_model];
					model.startSurfIndex = model.surfaceCount ? model.startSurfIndex : i;
					model.surfaceCount++;
				}
			}

			void write_cells()
			{
				auto* world = this->world_;
				auto& dpvs = world->dpvs;
				std::vector<gfxworld::tree_item> items;
				for (auto i = 0u; i < dpvs.staticSurfaceCount; i++)
				{
					items.push_back({dpvs.surfacesBounds[i].bounds, i, false});
				}
				for (auto i = 0u; i < dpvs.smodelCount; i++)
				{
					items.push_back({dpvs.smodelInsts[i].bounds, i, true});
				}

				const auto tree = gfxworld::build_tree(std::move(items), {}, this->allocator_);
				dpvs.sortedSurfIndex = copy_array(tree.surfaces, this->allocator_);
				world->aabbTreeCounts = this->allocator_.allocate<target::GfxCellTreeCount>();
				world->aabbTreeCounts->aabbTreeCount = static_cast<int>(tree.nodes.size());
				world->aabbTrees = this->allocator_.allocate<target::GfxCellTree>();
				world->aabbTrees->aabbTree = copy_array(tree.nodes, this->allocator_);
				world->cells = this->allocator_.allocate<target::GfxCell>();
				world->cells->bounds = tree.nodes.front().bounds;
				world->shadowBounds = world->cells->bounds;
			}

			void write_runtime_data()
			{
				auto* world = this->world_;
				auto& dpvs = world->dpvs;
				world->shadowGeom = this->allocator_.allocate_array<target::GfxShadowGeometry>(world->primaryLightCount);
				world->shadowGeomOptimized = this->allocator_.allocate_array<target::GfxShadowGeometry>(world->primaryLightCount);
				auto& sun = world->shadowGeom[sun_light]; // the game adds the surfaces (0x1405D2D50)
				sun.smodelCount = static_cast<unsigned short>(dpvs.smodelCount);
				sun.smodelIndex = this->allocator_.allocate_array<unsigned short>(dpvs.smodelCount);
				std::iota(sun.smodelIndex, sun.smodelIndex + dpvs.smodelCount, static_cast<unsigned short>(0));

				dpvs.smodelVisDataCount = (dpvs.smodelCount + 31) >> 5;
				dpvs.surfaceVisDataCount = (dpvs.staticSurfaceCount + 31) >> 5;
				dpvs.sunShadowOptCount = 1;
				dpvs.sunSurfVisDataCount = (dpvs.surfaceVisDataCount + 31) & ~31u;
				for (auto& data : dpvs.smodelVisData) data = this->allocate(dpvs.smodelVisDataCount);
				for (auto& data : dpvs.smodelUnknownVisData) data = this->allocate(dpvs.smodelVisDataCount);
				for (auto& data : dpvs.surfaceVisData) data = this->allocate(dpvs.surfaceVisDataCount);
				for (auto& data : dpvs.surfaceUnknownVisData) data = this->allocate(dpvs.surfaceVisDataCount);
				for (auto& data : dpvs.smodelUmbraVisData) data = this->allocate(dpvs.smodelVisDataCount + 1);
				for (auto& data : dpvs.surfaceUmbraVisData) data = this->allocate(dpvs.surfaceVisDataCount);
				dpvs.unknownSModelVisData1 = this->allocate(dpvs.smodelVisDataCount);
				dpvs.unknownSModelVisData2 = this->allocate(2 * dpvs.smodelVisDataCount);
				dpvs.tessellationCutoffVisData = this->allocate(dpvs.surfaceVisDataCount);
				dpvs.surfaceCastsSunShadow = this->allocate(dpvs.surfaceVisDataCount);
				dpvs.surfaceCastsSunShadowOpt = this->allocate(dpvs.sunShadowOptCount * dpvs.sunSurfVisDataCount);
				dpvs.surfaceDeptAndSurf = this->allocator_.allocate_array<target::GfxDepthAndSurf>(dpvs.staticSurfaceCount);
				dpvs.surfaceMaterials = this->allocator_.allocate_array<target::GfxDrawSurf>(world->surfaceCount);
				dpvs.lodData = this->allocate(dpvs.smodelCount + 1);
				std::iota(dpvs.lodData + 1, dpvs.lodData + dpvs.smodelCount + 1, 0u); // umbra smodel id -> index (0x14009BF08)

				auto* constant_buffer = this->allocator_.allocate<char>();
				dpvs.constantBuffersLit = this->allocator_.allocate_array<target::GfxWorldDpvsVoid>(dpvs.smodelCount);
				dpvs.constantBuffersAmbient = this->allocator_.allocate_array<target::GfxWorldDpvsVoid>(dpvs.smodelCount);
				std::fill_n(dpvs.constantBuffersLit, dpvs.smodelCount, constant_buffer);
				std::fill_n(dpvs.constantBuffersAmbient, dpvs.smodelCount, constant_buffer);

				world->dpvsPlanes.sceneEntCellBits = this->allocate(static_cast<std::size_t>(world->dpvsPlanes.cellCount) << 9);
				world->cellCasterBits = this->allocate(1);
				world->cellHasSunLitSurfsBits = this->allocate(1);
				world->lightRegion = this->allocator_.allocate_array<target::GfxLightRegion>(world->primaryLightCount);
			}

			static std::uint32_t add_box(umbra::tome_input& input, const target::Bounds& bounds)
			{
				float mins[3], maxs[3];
				for (auto axis = 0; axis < 3; axis++)
				{
					mins[axis] = bounds.midPoint[axis] - bounds.halfSize[axis];
					maxs[axis] = bounds.midPoint[axis] + bounds.halfSize[axis];
				}

				return input.add_box_model(mins, maxs);
			}

			void build_umbra_tome()
			{
				constexpr auto world_half_size = 262144.0f;
				constexpr auto box_target = umbra::SCENE_OBJECT_TARGET | umbra::SCENE_OBJECT_VOLUME;
				auto* world = this->world_;
				const auto& dpvs = world->dpvs;
				if (umbra::find_generator().empty())
				{
					ZONETOOL_WARNING("umbra: umbra-tomegen.exe not found, the world has no tome");
					return;
				}

				umbra::tome_input input;
				input.name = world->baseName;
				umbra::scene_view_volume view{};
				for (auto axis = 0; axis < 3; axis++)
				{
					const auto extent = std::min(world->cells->bounds.halfSize[axis], 4096.0f);
					view.mins[axis] = -extent;
					view.maxs[axis] = extent;
				}
				input.view_volumes.emplace_back(view);

				const auto world_box = add_box(input, {{0.0f, 0.0f, 0.0f}, {world_half_size, world_half_size, world_half_size}});
				for (auto sorted = 0u; sorted < dpvs.staticSurfaceCount; sorted++)
				{
					const auto& surface = this->surfaces_[dpvs.sortedSurfIndex[sorted]];
					umbra::tome_model model;
					for (const auto& vertex : surface.vertices)
					{
						model.vertices.insert(model.vertices.end(), vertex.xyz, vertex.xyz + 3);
					}
					model.indices.assign(surface.indices.begin(), surface.indices.end());
					input.models.emplace_back(std::move(model));
					input.objects.push_back({static_cast<std::uint32_t>(input.models.size() - 1), umbra::USER_ID_SURFACE | sorted,
						static_cast<std::uint32_t>(umbra::SCENE_OBJECT_TARGET)});
				}
				for (auto i = 0u; i < dpvs.smodelCount; i++)
				{
					input.objects.push_back({add_box(input, dpvs.smodelInsts[i].bounds), umbra::USER_ID_SMODEL | (i + 1), box_target});
				}

				const auto always_visible = static_cast<std::uint32_t>(umbra::USER_ID_SMODEL); // lodData[0] (0x14009BF08)
				input.objects.push_back({world_box, always_visible, box_target});

				umbra::tome_result result;
				if (!umbra::generate_tome(input, result, [](const std::string&) {}))
				{
					ZONETOOL_WARNING("umbra: %s, the world has no tome", result.error.data());
					return;
				}

				const auto ids = umbra::read_user_ids(result.data.data(), result.data.size());
				const std::unordered_set<std::uint32_t> present(ids.begin(), ids.end());
				std::vector<std::uint32_t> dropped;
				for (const auto& object : input.objects)
				{
					if (!present.contains(object.user_id))
					{
						dropped.emplace_back(object.user_id);
					}
				}

				constexpr auto max_object_ids = 4096u; // stack array (0x14009BEB8)
				if (!dropped.empty() && (dropped.size() >= max_object_ids || !umbra::add_user_ids(result.data, dropped, always_visible)))
				{
					ZONETOOL_WARNING("umbra: %zu targets are missing, the world has no tome", dropped.size());
					return;
				}

				world->umbraTomeSize = static_cast<unsigned int>(result.data.size());
				world->umbraTomeData = this->allocator_.allocate_array<char>(result.data.size());
				std::memcpy(world->umbraTomeData, result.data.data(), result.data.size());
				ZONETOOL_INFO("umbra: %zu bytes, %zu dropped targets, %.1f s", result.data.size(), dropped.size(), result.generation_seconds);
			}
		};
	}

	void dump_world(const source& map)
	{
		world_builder(map).run();
	}
}
