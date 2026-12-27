#include <std_include.hpp>

#include "../include.hpp"
#include "clipmap.hpp"
#include "mapents.hpp"
#include "xmodel.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace clipmap
	{
		namespace
		{
			void convert_leaf(zonetool::iw4::cLeaf_t& leaf, const zonetool::iw3::cLeaf_t& source)
			{
				leaf.firstCollAabbIndex = source.firstCollAabbIndex;
				leaf.collAabbCount = source.collAabbCount;
				leaf.brushContents = source.brushContents;
				leaf.terrainContents = source.terrainContents;
				compute_bounds(leaf.bounds, source.mins, source.maxs);
				leaf.leafBrushNode = source.leafBrushNode;
			}

			void build_smodel_nodes(zonetool::iw4::clipMap_t* clipmap, x86::allocator& allocator)
			{
				float mins[3]{};
				float maxs[3]{};

				for (unsigned int i = 0; i < clipmap->numStaticModels; i++)
				{
					const auto& bounds = clipmap->staticModelList[i].absBounds;
					for (auto axis = 0; axis < 3; axis++)
					{
						const auto low = bounds.midPoint[axis] - bounds.halfSize[axis];
						const auto high = bounds.midPoint[axis] + bounds.halfSize[axis];
						mins[axis] = i == 0 ? low : std::min(mins[axis], low);
						maxs[axis] = i == 0 ? high : std::max(maxs[axis], high);
					}
				}

				const auto node = allocator.allocate<zonetool::iw4::SModelAabbNode>();
				compute_bounds(node->bounds, mins, maxs);
				node->firstChild = 0;
				node->childCount = static_cast<short>(clipmap->numStaticModels);

				clipmap->smodelNodeCount = 1;
				clipmap->smodelNodes = node;
			}

			void add_stage(zonetool::iw4::MapEnts* map_ents, x86::allocator& allocator)
			{
				const auto stage = allocator.allocate<zonetool::iw4::Stage>();
				stage->name = allocator.duplicate_string("stage 0");
				stage->triggerIndex = 0x400;
				stage->sunPrimaryLightIndex = 1;

				map_ents->stageCount = 1;
				map_ents->stages = stage;
			}

			template <typename T>
			T& append(x86::pointer<T>& list, const std::size_t count, x86::allocator& allocator)
			{
				const auto items = allocator.allocate<T>(count + 1);
				std::copy_n(list.get(), count, items);
				list = items;
				return items[count];
			}

			template <typename T>
			void rebase(x86::pointer<T>& field, const T* from, T* to, const std::size_t count)
			{
				if (field && field.get() >= from && field.get() < from + count)
				{
					field = to + (field.get() - from);
				}
			}

			void add_box_edges(zonetool::iw4::clipMap_t* clipmap, x86::allocator& allocator)
			{
				static const std::array<unsigned char, 24> box_edges
				{
					2, 4, 3, 5, 5, 3, 4, 2, 5, 1, 4, 0, 0, 4, 1, 5, 0, 2, 1, 3, 3, 1, 2, 0,
				};

				const auto edges = allocator.allocate<unsigned char>(clipmap->numBrushEdges + box_edges.size());
				std::copy_n(clipmap->brushEdges.get(), clipmap->numBrushEdges, edges);
				std::ranges::copy(box_edges, edges + clipmap->numBrushEdges);

				for (auto i = 0; i < clipmap->numBrushes; i++)
				{
					rebase(clipmap->brushes[i].baseAdjacentSide, clipmap->brushEdges.get(), edges, clipmap->numBrushEdges);
				}

				clipmap->brushEdges = edges;
				clipmap->numBrushEdges += static_cast<unsigned int>(box_edges.size());
			}

			void add_crate_model(zonetool::iw4::clipMap_t* clipmap, x86::allocator& allocator)
			{
				const auto contents = 0x8031640;

				auto& material = append(clipmap->materials, clipmap->numMaterials, allocator);
				material.material = allocator.duplicate_string("clip_nosight_metal");
				material.surfaceFlags = 0xD440A0;
				material.contentFlags = contents;

				const auto first_edge = clipmap->numBrushEdges;
				add_box_edges(clipmap, allocator);

				auto& brush = append(clipmap->brushes, clipmap->numBrushes, allocator);
				brush.baseAdjacentSide = clipmap->brushEdges.get() + first_edge;
				for (auto side = 0; side < 6; side++)
				{
					static const unsigned char first_offsets[6]{0, 8, 16, 4, 12, 20};
					brush.axialMaterialNum[side / 3][side % 3] = static_cast<short>(clipmap->numMaterials);
					brush.firstAdjacentSideOffsets[side / 3][side % 3] = first_offsets[side];
					brush.edgeCount[side / 3][side % 3] = 4;
				}

				append(clipmap->brushBounds, clipmap->numBrushes, allocator) = get_crate_bounds(0.0f);
				append(clipmap->brushContents, clipmap->numBrushes, allocator) = contents;

				const auto leaf_brushes = clipmap->leafbrushes.get();
				auto& leaf_brush = append(clipmap->leafbrushes, clipmap->numLeafBrushes, allocator);
				leaf_brush = clipmap->numBrushes;

				auto& node = append(clipmap->leafbrushNodes, clipmap->leafbrushNodesCount, allocator);
				node.leafBrushCount = 1;
				node.contents = contents;
				node.data.leaf.brushes = &leaf_brush;

				for (unsigned int i = 0; i < clipmap->leafbrushNodesCount; i++)
				{
					if (clipmap->leafbrushNodes[i].leafBrushCount > 0)
					{
						rebase(clipmap->leafbrushNodes[i].data.leaf.brushes, leaf_brushes, clipmap->leafbrushes.get(), clipmap->numLeafBrushes);
					}
				}

				auto& model = append(clipmap->cmodels, clipmap->numSubModels, allocator);
				model.bounds = get_crate_bounds(1.0f);
				model.radius = std::hypot(std::abs(model.bounds.midPoint[0]) + model.bounds.halfSize[0],
					std::abs(model.bounds.midPoint[1]) + model.bounds.halfSize[1], std::abs(model.bounds.midPoint[2]) + model.bounds.halfSize[2]);
				model.leaf.firstCollAabbIndex = static_cast<unsigned short>(clipmap->aabbTreeCount);
				model.leaf.brushContents = contents;
				model.leaf.bounds = get_crate_bounds(0.125f);
				model.leaf.leafBrushNode = static_cast<int>(clipmap->leafbrushNodesCount);

				clipmap->numMaterials++;
				clipmap->numBrushes++;
				clipmap->numLeafBrushes++;
				clipmap->leafbrushNodesCount++;
				clipmap->numSubModels++;
			}
		}

		bool needs_crate_model(const std::string& map_name)
		{
			return map_name.starts_with("maps/mp/");
		}

		zonetool::iw4::Bounds get_crate_bounds(const float padding)
		{
			return {{-1.0f, 0.25f, 0.0f}, {29.0f + padding, 16.75f + padding, 15.0f + padding}}; // com_plasticcase_green_big_us_dirt
		}

		void compute_bounds(zonetool::iw4::Bounds& bounds, const float* mins, const float* maxs)
		{
			for (auto axis = 0; axis < 3; axis++)
			{
				bounds.midPoint[axis] = (mins[axis] + maxs[axis]) * 0.5f;
				bounds.halfSize[axis] = (maxs[axis] - mins[axis]) * 0.5f;
			}
		}

		zonetool::iw4::clipMap_t* convert(zonetool::iw3::clipMap_t* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::clipMap_t>();

			COPY_POINTER_RAW(name);
			COPY_VALUE(isInUse);

			COPY_VALUE(planeCount);
			COPY_POINTER_RAW(planes);

			new_asset->numStaticModels = asset->numStaticModels;
			const auto static_models = allocator.allocate<zonetool::iw4::cStaticModel_t>(asset->numStaticModels);
			std::unordered_map<zonetool::iw3::XModel*, zonetool::iw4::XModel*> converted_models;
			for (unsigned int i = 0; i < asset->numStaticModels; i++)
			{
				const auto& source = asset->staticModelList[i];
				auto& model = static_models[i];

				if (const auto source_model = source.xmodel.get())
				{
					auto& converted = converted_models[source_model];
					if (!converted)
					{
						converted = xmodel::convert(source_model, allocator);
					}
					model.xmodel = converted;
				}
				std::memcpy(model.origin, source.origin, sizeof(model.origin));
				std::memcpy(model.invScaledAxis, source.invScaledAxis, sizeof(model.invScaledAxis));
				compute_bounds(model.absBounds, source.absmin, source.absmax);
			}
			new_asset->staticModelList = static_models;

			new_asset->numMaterials = asset->numMaterials;
			const auto materials = allocator.allocate<zonetool::iw4::dmaterial_t>(asset->numMaterials);
			for (unsigned int i = 0; i < asset->numMaterials; i++)
			{
				const auto& source = asset->materials[i];
				materials[i].material = allocator.duplicate_string(source.material);
				materials[i].surfaceFlags = source.surfaceFlags;
				materials[i].contentFlags = source.contentFlags;
			}
			new_asset->materials = materials;

			new_asset->numBrushSides = asset->numBrushSides;
			const auto sides = allocator.allocate<zonetool::iw4::cbrushside_t>(asset->numBrushSides);
			for (unsigned int i = 0; i < asset->numBrushSides; i++)
			{
				const auto& source = asset->brushsides[i];
				sides[i].plane.value = source.plane.value;
				sides[i].materialNum = static_cast<unsigned short>(source.materialNum);
				sides[i].firstAdjacentSideOffset = static_cast<char>(source.firstAdjacentSideOffset);
				sides[i].edgeCount = source.edgeCount;
			}
			new_asset->brushsides = sides;

			COPY_VALUE(numBrushEdges);
			COPY_POINTER_RAW(brushEdges);

			COPY_VALUE(numNodes);
			COPY_POINTER_RAW(nodes);

			new_asset->numLeafs = asset->numLeafs;
			const auto leafs = allocator.allocate<zonetool::iw4::cLeaf_t>(asset->numLeafs);
			for (unsigned int i = 0; i < asset->numLeafs; i++)
			{
				convert_leaf(leafs[i], asset->leafs[i]);
			}
			new_asset->leafs = leafs;

			COPY_VALUE(leafbrushNodesCount);
			COPY_POINTER_RAW(leafbrushNodes);

			COPY_VALUE(numLeafBrushes);
			COPY_POINTER_RAW(leafbrushes);

			COPY_VALUE(numLeafSurfaces);
			COPY_POINTER_RAW(leafsurfaces);

			COPY_VALUE(vertCount);
			COPY_POINTER_RAW(verts);

			COPY_VALUE(triCount);
			COPY_POINTER_RAW(triIndices);
			COPY_POINTER_RAW(triEdgeIsWalkable);

			COPY_VALUE(borderCount);
			COPY_POINTER_RAW(borders);

			COPY_VALUE(partitionCount);
			COPY_POINTER_RAW(partitions);

			new_asset->aabbTreeCount = asset->aabbTreeCount;
			const auto trees = allocator.allocate<zonetool::iw4::CollisionAabbTree>(asset->aabbTreeCount);
			for (auto i = 0; i < asset->aabbTreeCount; i++)
			{
				const auto& source = asset->aabbTrees[i];
				std::memcpy(trees[i].midPoint, source.origin, sizeof(trees[i].midPoint));
				std::memcpy(trees[i].halfSize, source.halfSize, sizeof(trees[i].halfSize));
				trees[i].materialIndex = source.materialIndex;
				trees[i].childCount = source.childCount;
				static_assert(sizeof(trees[i].u) == sizeof(source.u));
				std::memcpy(&trees[i].u, &source.u, sizeof(source.u));
			}
			new_asset->aabbTrees = trees;

			new_asset->numSubModels = asset->numSubModels;
			const auto cmodels = allocator.allocate<zonetool::iw4::cmodel_t>(asset->numSubModels);
			for (unsigned int i = 0; i < asset->numSubModels; i++)
			{
				const auto& source = asset->cmodels[i];
				compute_bounds(cmodels[i].bounds, source.mins, source.maxs);
				cmodels[i].radius = source.radius;
				convert_leaf(cmodels[i].leaf, source.leaf);
			}
			new_asset->cmodels = cmodels;

			new_asset->numBrushes = asset->numBrushes;
			const auto brushes = allocator.allocate<zonetool::iw4::cbrush_t>(asset->numBrushes);
			const auto brush_bounds = allocator.allocate<zonetool::iw4::Bounds>(asset->numBrushes);
			const auto brush_contents = allocator.allocate<int>(asset->numBrushes);
			for (unsigned int i = 0; i < asset->numBrushes; i++)
			{
				const auto& source = asset->brushes[i];
				auto& brush = brushes[i];

				brush.numsides = static_cast<unsigned short>(source.numsides);
				brush.glassPieceIndex = 0;

				if (const auto source_sides = source.sides.get())
				{
					const auto side_index = source_sides - asset->brushsides.get();
					brush.sides = &sides[side_index];
				}

				brush.baseAdjacentSide.value = source.baseAdjacentSide.value;

				for (auto x = 0; x < 2; x++)
				{
					for (auto y = 0; y < 3; y++)
					{
						brush.axialMaterialNum[x][y] = source.axialMaterialNum[x][y];
						brush.firstAdjacentSideOffsets[x][y] = static_cast<unsigned char>(source.firstAdjacentSideOffsets[x][y]);
						brush.edgeCount[x][y] = static_cast<unsigned char>(source.edgeCount[x][y]);
					}
				}

				compute_bounds(brush_bounds[i], source.mins, source.maxs);
				brush_contents[i] = source.contents;
			}
			new_asset->brushes = brushes;
			new_asset->brushBounds = brush_bounds;
			new_asset->brushContents = brush_contents;

			if (needs_crate_model(asset->name.get()))
			{
				add_crate_model(new_asset, allocator);
			}

			const auto map_ents = mapents::convert(asset->mapEnts.get(), asset, allocator);
			new_asset->mapEnts = map_ents;

			build_smodel_nodes(new_asset, allocator);

			for (auto list = 0; list < 2; list++)
			{
				const auto count = asset->dynEntCount[list];
				new_asset->dynEntCount[list] = count;

				const auto definitions = allocator.allocate<zonetool::iw4::DynEntityDef>(count);
				const auto poses = allocator.allocate<zonetool::iw4::DynEntityPose>(count);
				const auto clients = allocator.allocate<zonetool::iw4::DynEntityClient>(count);
				const auto collisions = allocator.allocate<zonetool::iw4::DynEntityColl>(count);

				for (unsigned int i = 0; i < count; i++)
				{
					const auto& source = asset->dynEntDefList[list][i];
					auto& definition = definitions[i];

					definition.type = static_cast<zonetool::iw4::DynEntityType>(source.type);
					std::memcpy(&definition.pose, &source.pose, sizeof(definition.pose));
					definition.xModel.value = source.xModel.value;
					definition.brushModel = source.brushModel;
					definition.physicsBrushModel = source.physicsBrushModel;
					definition.destroyFx.value = source.destroyFx.value;
					definition.physPreset.value = source.physPreset.value;
					definition.health = source.health;
					std::memcpy(&definition.mass, &source.mass, sizeof(definition.mass));
					definition.contents = source.contents;

					std::memcpy(&poses[i], &asset->dynEntPoseList[list][i], sizeof(poses[i]));

					const auto& source_client = asset->dynEntClientList[list][i];
					clients[i].physObjId = source_client.physObjId;
					clients[i].flags = source_client.flags;
					clients[i].lightingHandle = source_client.lightingHandle;
					clients[i].health = source_client.health;
					clients[i].contents = source.contents;

					std::memcpy(&collisions[i], &asset->dynEntCollList[list][i], sizeof(collisions[i]));
				}

				new_asset->dynEntDefList[list] = definitions;
				new_asset->dynEntPoseList[list] = poses;
				new_asset->dynEntClientList[list] = clients;
				new_asset->dynEntCollList[list] = collisions;
			}

			COPY_VALUE(checksum);

			add_stage(map_ents, allocator);

			return new_asset;
		}
	}
}
