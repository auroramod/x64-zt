#include <std_include.hpp>
#include "../include.hpp"
#include "clipmap.hpp"
#include "fxeffectdef.hpp"

#include <iw6/assets/clipmap.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace clipmap
	{
		namespace
		{
			zonetool::iw6::CSurfaceFlags surf_flags_conversion_table[31]
			{
				zonetool::iw6::SURF_FLAG_DEFAULT,
				zonetool::iw6::SURF_FLAG_BARK,
				zonetool::iw6::SURF_FLAG_BRICK,
				zonetool::iw6::SURF_FLAG_CARPET,
				zonetool::iw6::SURF_FLAG_CLOTH,
				zonetool::iw6::SURF_FLAG_CONCRETE,
				zonetool::iw6::SURF_FLAG_DIRT,
				zonetool::iw6::SURF_FLAG_FLESH,
				zonetool::iw6::SURF_FLAG_FOLIAGE,
				zonetool::iw6::SURF_FLAG_GLASS,
				zonetool::iw6::SURF_FLAG_GRASS,
				zonetool::iw6::SURF_FLAG_GRAVEL,
				zonetool::iw6::SURF_FLAG_ICE,
				zonetool::iw6::SURF_FLAG_METAL,
				zonetool::iw6::SURF_FLAG_MUD,
				zonetool::iw6::SURF_FLAG_PAPER,
				zonetool::iw6::SURF_FLAG_PLASTER,
				zonetool::iw6::SURF_FLAG_ROCK,
				zonetool::iw6::SURF_FLAG_SAND,
				zonetool::iw6::SURF_FLAG_SNOW,
				zonetool::iw6::SURF_FLAG_WATER,
				zonetool::iw6::SURF_FLAG_WOOD,
				zonetool::iw6::SURF_FLAG_ASPHALT,
				zonetool::iw6::SURF_FLAG_CERAMIC,
				zonetool::iw6::SURF_FLAG_PLASTIC,
				zonetool::iw6::SURF_FLAG_RUBBER,
				zonetool::iw6::SURF_FLAG_CUSHION,
				zonetool::iw6::SURF_FLAG_FRUIT,
				zonetool::iw6::SURF_FLAG_PAINTEDMETAL,
				zonetool::iw6::SURF_FLAG_RIOTSHIELD,
				zonetool::iw6::SURF_FLAG_SLUSH,
			};

			int convert_surf_flags(int flags)
			{
				int iw6_flags = surf_flags_conversion_table[flags >> 20];
				auto convert = [&](zonetool::iw5::CSurfaceFlags a, zonetool::iw6::CSurfaceFlags b)
				{
					iw6_flags |= ((flags & a) == a) ? b : 0;
				};
				//convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_OPAQUEGLASS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_OPAQUEGLASS);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_CLIPMISSILE, zonetool::iw6::CSurfaceFlags::SURF_FLAG_CLIPMISSILE);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_AI_NOSIGHT, zonetool::iw6::CSurfaceFlags::SURF_FLAG_AI_NOSIGHT);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_CLIPSHOT, zonetool::iw6::CSurfaceFlags::SURF_FLAG_CLIPSHOT);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_PLAYERCLIP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_PLAYERCLIP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_MONSTERCLIP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_MONSTERCLIP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_AICLIPALLOWDEATH, zonetool::iw6::CSurfaceFlags::SURF_FLAG_AICLIPALLOWDEATH);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_VEHICLECLIP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_VEHICLECLIP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_ITEMCLIP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_ITEMCLIP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NODROP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NODROP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NONSOLID, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NONSOLID);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_DETAIL, zonetool::iw6::CSurfaceFlags::SURF_FLAG_DETAIL);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_STRUCTURAL, zonetool::iw6::CSurfaceFlags::SURF_FLAG_STRUCTURAL);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_PORTAL, zonetool::iw6::CSurfaceFlags::SURF_FLAG_PORTAL);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_CANSHOOTCLIP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_CANSHOOTCLIP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_ORIGIN, zonetool::iw6::CSurfaceFlags::SURF_FLAG_ORIGIN);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_SKY, zonetool::iw6::CSurfaceFlags::SURF_FLAG_SKY);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOCASTSHADOW, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOCASTSHADOW);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_PHYSICSGEOM, zonetool::iw6::CSurfaceFlags::SURF_FLAG_PHYSICSGEOM);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_LIGHTPORTAL, zonetool::iw6::CSurfaceFlags::SURF_FLAG_LIGHTPORTAL);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_OUTDOORBOUNDS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_OUTDOORBOUNDS);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_SLICK, zonetool::iw6::CSurfaceFlags::SURF_FLAG_SLICK);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOIMPACT, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOIMPACT);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOMARKS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOMARKS);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOPENETRATE, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOPENETRATE);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_LADDER, zonetool::iw6::CSurfaceFlags::SURF_FLAG_LADDER);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NODAMAGE, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NODAMAGE);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_MANTLEON, zonetool::iw6::CSurfaceFlags::SURF_FLAG_MANTLEON);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_MANTLEOVER, zonetool::iw6::CSurfaceFlags::SURF_FLAG_MANTLEOVER);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_STAIRS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_STAIRS);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_SOFT, zonetool::iw6::CSurfaceFlags::SURF_FLAG_SOFT);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOSTEPS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOSTEPS);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NODRAW, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NODRAW);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NOLIGHTMAP, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NOLIGHTMAP);
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_NODLIGHT, zonetool::iw6::CSurfaceFlags::SURF_FLAG_NODLIGHT);
				return iw6_flags;
			}
		}

		void GenerateIW6ClipInfo(zonetool::iw6::ClipInfo* info, zonetool::iw5::ClipInfo* dinfo, utils::memory::allocator& mem)
		{
			if (!dinfo)
			{
				info = nullptr;
				return;
			}

			info->planeCount = dinfo->planeCount;
			info->planes = reinterpret_cast<zonetool::iw6::cplane_s*>(native(dinfo->planes));

			info->numMaterials = dinfo->numMaterials;
			info->materials = mem.allocate_array<zonetool::iw6::ClipMaterial>(info->numMaterials);
			for (unsigned int i = 0; i < info->numMaterials; i++)
			{
				info->materials[i].name = dinfo->materials[i].name;
				info->materials[i].surfaceFlags = convert_surf_flags(dinfo->materials[i].surfaceFlags);
				info->materials[i].contents = dinfo->materials[i].contents;
			}

			std::unordered_map<cbrushside_t*, zonetool::iw6::cbrushside_t*> mapped_brush_sides;

			info->numBrushSides = dinfo->numBrushSides;
			info->brushsides = mem.allocate_array<zonetool::iw6::cbrushside_t>(info->numBrushSides);
			for (unsigned int i = 0; i < info->numBrushSides; i++)
			{
				mapped_brush_sides[&dinfo->brushsides[i]] = &info->brushsides[i];

				info->brushsides[i].plane = reinterpret_cast<zonetool::iw6::cplane_s*>(native(dinfo->brushsides[i].plane));
				info->brushsides[i].materialNum = dinfo->brushsides[i].materialNum;
				info->brushsides[i].firstAdjacentSideOffset = dinfo->brushsides[i].firstAdjacentSideOffset;
				info->brushsides[i].edgeCount = dinfo->brushsides[i].edgeCount;
			}

			info->numBrushEdges = dinfo->numBrushEdges;
			info->brushEdges = reinterpret_cast<zonetool::iw6::cbrushedge_t*>(native(dinfo->brushEdges));

			info->leafbrushNodesCount = dinfo->leafbrushNodesCount;
			info->leafbrushNodes = mem.allocate_array<zonetool::iw6::cLeafBrushNode_s>(info->leafbrushNodesCount);
			for (unsigned int i = 0; i < info->leafbrushNodesCount; i++)
			{
				info->leafbrushNodes[i].axis = dinfo->leafbrushNodes[i].axis;
				info->leafbrushNodes[i].leafBrushCount = dinfo->leafbrushNodes[i].leafBrushCount;
				info->leafbrushNodes[i].contents = dinfo->leafbrushNodes[i].contents;
				if (info->leafbrushNodes[i].leafBrushCount > 0)
				{
					info->leafbrushNodes[i].data.leaf.brushes = dinfo->leafbrushNodes[i].data.leaf.brushes;
				}
				else
				{
					memcpy(&info->leafbrushNodes[i].data.children, &dinfo->leafbrushNodes[i].data.children,
						sizeof(dinfo->leafbrushNodes[i].data.children));
				}
			}

			info->numLeafBrushes = dinfo->numLeafBrushes;
			info->leafbrushes = dinfo->leafbrushes;

			info->numBrushes = dinfo->numBrushes;
			info->brushes = mem.allocate_array<zonetool::iw6::cbrush_t>(info->numBrushes);
			for (unsigned int i = 0; i < info->numBrushes; i++)
			{
				info->brushes[i].numsides = dinfo->brushes[i].numsides;
				info->brushes[i].glassPieceIndex = dinfo->brushes[i].glassPieceIndex;

				if (dinfo->brushes[i].sides)
					info->brushes[i].sides = mapped_brush_sides.find(dinfo->brushes[i].sides)->second;

				//info->brushes[i].sides = reinterpret_cast<zonetool::iw6::cbrushside_t*>(native(dinfo->brushes[i].sides));
				info->brushes[i].baseAdjacentSide = reinterpret_cast<zonetool::iw6::cbrushedge_t*>(native(dinfo->brushes[i].baseAdjacentSide));

				info->brushes[i].axialMaterialNum[0][0] = dinfo->brushes[i].axialMaterialNum[0][0];
				info->brushes[i].axialMaterialNum[0][1] = dinfo->brushes[i].axialMaterialNum[0][1];
				info->brushes[i].axialMaterialNum[0][2] = dinfo->brushes[i].axialMaterialNum[0][2];
				info->brushes[i].axialMaterialNum[1][0] = dinfo->brushes[i].axialMaterialNum[1][0];
				info->brushes[i].axialMaterialNum[1][1] = dinfo->brushes[i].axialMaterialNum[1][1];
				info->brushes[i].axialMaterialNum[1][2] = dinfo->brushes[i].axialMaterialNum[1][2];

				info->brushes[i].firstAdjacentSideOffsets[0][0] = dinfo->brushes[i].firstAdjacentSideOffsets[0][0];
				info->brushes[i].firstAdjacentSideOffsets[0][1] = dinfo->brushes[i].firstAdjacentSideOffsets[0][1];
				info->brushes[i].firstAdjacentSideOffsets[0][2] = dinfo->brushes[i].firstAdjacentSideOffsets[0][2];
				info->brushes[i].firstAdjacentSideOffsets[1][0] = dinfo->brushes[i].firstAdjacentSideOffsets[1][0];
				info->brushes[i].firstAdjacentSideOffsets[1][1] = dinfo->brushes[i].firstAdjacentSideOffsets[1][1];
				info->brushes[i].firstAdjacentSideOffsets[1][2] = dinfo->brushes[i].firstAdjacentSideOffsets[1][2];

				info->brushes[i].edgeCount[0][0] = dinfo->brushes[i].edgeCount[0][0];
				info->brushes[i].edgeCount[0][1] = dinfo->brushes[i].edgeCount[0][1];
				info->brushes[i].edgeCount[0][2] = dinfo->brushes[i].edgeCount[0][2];
				info->brushes[i].edgeCount[1][0] = dinfo->brushes[i].edgeCount[1][0];
				info->brushes[i].edgeCount[1][1] = dinfo->brushes[i].edgeCount[1][1];
				info->brushes[i].edgeCount[1][2] = dinfo->brushes[i].edgeCount[1][2];
			}

			info->brushBounds = reinterpret_cast<zonetool::iw6::Bounds*>(native(dinfo->brushBounds));
			info->brushContents = dinfo->brushContents;
		}

		zonetool::iw6::clipMap_t* GenerateIW6ClipMap(clipMap_t* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 clipMap_t structure
			const auto iw6_asset = mem.allocate<zonetool::iw6::clipMap_t>();

			iw6_asset->name = asset->name.get();
			iw6_asset->isInUse = asset->isInUse;
			GenerateIW6ClipInfo(&iw6_asset->info, &asset->info, mem);
			iw6_asset->pInfo = &iw6_asset->info;
			iw6_asset->numStaticModels = asset->numStaticModels;
			iw6_asset->staticModelList = mem.allocate_array<zonetool::iw6::cStaticModel_s>(iw6_asset->numStaticModels);
			for (unsigned int i = 0; i < iw6_asset->numStaticModels; i++)
			{
				iw6_asset->staticModelList[i].xmodel = name_reference<zonetool::iw6::XModel>(native(asset->staticModelList[i].xmodel), mem);
				memcpy(&iw6_asset->staticModelList[i].origin, &asset->staticModelList[i].origin, sizeof(zonetool::iw5::cStaticModel_s) - sizeof(zonetool::iw5::XModel*));
			}
			iw6_asset->numNodes = asset->numNodes;
			iw6_asset->nodes = mem.allocate_array<zonetool::iw6::cNode_t>(iw6_asset->numNodes);
			for (unsigned int i = 0; i < iw6_asset->numNodes; i++)
			{
				iw6_asset->nodes[i].plane = reinterpret_cast<zonetool::iw6::cplane_s*>(native(asset->nodes[i].plane));
				iw6_asset->nodes[i].children[0] = asset->nodes[i].children[0];
				iw6_asset->nodes[i].children[1] = asset->nodes[i].children[1];
			}
			iw6_asset->numLeafs = asset->numLeafs;
			iw6_asset->leafs = reinterpret_cast<zonetool::iw6::cLeaf_t *>(native(asset->leafs));
			iw6_asset->vertCount = asset->vertCount;
			iw6_asset->verts = reinterpret_cast<zonetool::iw6::vec3_t*>(native(asset->verts));
			iw6_asset->triCount = asset->triCount;
			iw6_asset->triIndices = asset->triIndices;
			iw6_asset->triEdgeIsWalkable = asset->triEdgeIsWalkable;
			iw6_asset->borderCount = asset->borderCount;
			iw6_asset->borders = reinterpret_cast<zonetool::iw6::CollisionBorder *>(native(asset->borders));
			iw6_asset->partitionCount = asset->partitionCount;
			iw6_asset->partitions = mem.allocate_array<zonetool::iw6::CollisionPartition>(iw6_asset->partitionCount);
			for (int i = 0; i < iw6_asset->partitionCount; i++)
			{
				iw6_asset->partitions[i].triCount = asset->partitions[i].triCount;
				iw6_asset->partitions[i].borderCount = asset->partitions[i].borderCount;
				iw6_asset->partitions[i].firstVertSegment = asset->partitions[i].firstVertSegment;
				iw6_asset->partitions[i].firstTri = asset->partitions[i].firstTri;
				iw6_asset->partitions[i].borders = reinterpret_cast<zonetool::iw6::CollisionBorder*>(native(asset->partitions[i].borders));
			}
			iw6_asset->aabbTreeCount = asset->aabbTreeCount;
			iw6_asset->aabbTrees = reinterpret_cast<zonetool::iw6::CollisionAabbTree*>(native(asset->aabbTrees));
			iw6_asset->numSubModels = asset->numSubModels;
			iw6_asset->cmodels = mem.allocate_array<zonetool::iw6::cmodel_t>(iw6_asset->numSubModels);
			for (unsigned int i = 0; i < iw6_asset->numSubModels; i++)
			{
				memcpy(&iw6_asset->cmodels[i].bounds, &asset->cmodels[i].bounds, sizeof(zonetool::iw5::Bounds) + sizeof(float));
				memcpy(&iw6_asset->cmodels[i].leaf, &asset->cmodels[i].leaf, sizeof(zonetool::iw5::cLeaf_t));

				iw6_asset->cmodels[i].info = nullptr; // mapped in h1
			}

			iw6_asset->mapEnts = mem.allocate<zonetool::iw6::MapEnts>();
			iw6_asset->mapEnts->name = asset->mapEnts->name.get();

			iw6_asset->stageCount = asset->stageCount;
			iw6_asset->stages = mem.allocate_array<zonetool::iw6::Stage>(iw6_asset->stageCount);
			for (unsigned int i = 0; i < iw6_asset->stageCount; i++)
			{
				iw6_asset->stages[i].name = asset->stages[i].name.get();
				memcpy(&iw6_asset->stages[i].origin, &asset->stages[i].origin, sizeof(float[3]));
				iw6_asset->stages[i].triggerIndex = asset->stages[i].triggerIndex;
				iw6_asset->stages[i].sunPrimaryLightIndex = asset->stages[i].sunPrimaryLightIndex;
			}
			iw6_asset->stageTrigger.count = 0;
			iw6_asset->stageTrigger.models = nullptr;
			iw6_asset->stageTrigger.hullCount = 0;
			iw6_asset->stageTrigger.hulls = nullptr;
			iw6_asset->stageTrigger.slabCount = 0;
			iw6_asset->stageTrigger.slabs = nullptr;

			iw6_asset->smodelNodeCount = asset->smodelNodeCount;
			iw6_asset->smodelNodes = reinterpret_cast<zonetool::iw6::SModelAabbNode*>(native(asset->smodelNodes));
			for (unsigned char i = 0; i < 2; i++)
			{
				iw6_asset->dynEntCount[i] = asset->dynEntCount[i];
				iw6_asset->dynEntDefList[i] = mem.allocate_array<zonetool::iw6::DynEntityDef>(iw6_asset->dynEntCount[i]);
				iw6_asset->dynEntPoseList[i] = reinterpret_cast<zonetool::iw6::DynEntityPose*>(native(asset->dynEntPoseList[i]));
				iw6_asset->dynEntClientList[i] = mem.allocate_array<zonetool::iw6::DynEntityClient>(iw6_asset->dynEntCount[i]);
				iw6_asset->dynEntCollList[i] = reinterpret_cast<zonetool::iw6::DynEntityColl*>(native(asset->dynEntCollList[i]));
				for (unsigned short j = 0; j < iw6_asset->dynEntCount[i]; j++)
				{
					iw6_asset->dynEntDefList[i][j].type = static_cast<zonetool::iw6::DynEntityType>(asset->dynEntDefList[i][j].type);
					memcpy(&iw6_asset->dynEntDefList[i][j].pose, &asset->dynEntDefList[i][j].pose, sizeof(zonetool::iw5::GfxPlacement));
					iw6_asset->dynEntDefList[i][j].baseModel = name_reference<zonetool::iw6::XModel>(native(asset->dynEntDefList[i][j].xModel), mem);
					iw6_asset->dynEntDefList[i][j].brushModel = asset->dynEntDefList[i][j].brushModel;
					iw6_asset->dynEntDefList[i][j].physicsBrushModel = asset->dynEntDefList[i][j].physicsBrushModel;
					iw6_asset->dynEntDefList[i][j].health = static_cast<decltype(iw6_asset->dynEntDefList[i][j].health)>(asset->dynEntDefList[i][j].health);
					iw6_asset->dynEntDefList[i][j].destroyFx = name_reference<zonetool::iw6::FxEffectDef>(native(asset->dynEntDefList[i][j].destroyFx), mem);
					if (const auto effect = iw6_asset->dynEntDefList[i][j].destroyFx)
					{
						effect->name = fxeffectdef::get_effect_name(effect->name, mem);
					}
					iw6_asset->dynEntDefList[i][j].physPreset = name_reference<zonetool::iw6::PhysPreset>(native(asset->dynEntDefList[i][j].physPreset), mem);
					iw6_asset->dynEntDefList[i][j].hinge = reinterpret_cast<zonetool::iw6::DynEntityHingeDef*>(native(asset->dynEntDefList[i][j].hinge));
					iw6_asset->dynEntDefList[i][j].linkTo = nullptr;
					memcpy(&iw6_asset->dynEntDefList[i][j].mass, &asset->dynEntDefList[i][j].mass, sizeof(zonetool::iw5::PhysMass) + sizeof(int));

					iw6_asset->dynEntClientList[i][j].physObjId = asset->dynEntClientList[i]->physObjId;
					iw6_asset->dynEntClientList[i][j].flags = asset->dynEntClientList[i]->flags;
					iw6_asset->dynEntClientList[i][j].lightingHandle = asset->dynEntClientList[i]->lightingHandle;
					iw6_asset->dynEntClientList[i][j].health = static_cast<decltype(iw6_asset->dynEntClientList[i][j].health)>(asset->dynEntClientList[i]->health);
					iw6_asset->dynEntClientList[i][j].hinge = nullptr;
					iw6_asset->dynEntClientList[i][j].activeModel = nullptr;
					iw6_asset->dynEntClientList[i][j].contents = 0;
				}
			}
			iw6_asset->checksum = asset->checksum;

			return iw6_asset;
		}

		zonetool::iw6::clipMap_t* convert(clipMap_t* asset, utils::memory::allocator& allocator)
		{
			return GenerateIW6ClipMap(asset, allocator);
		}

		void dump(clipMap_t* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::clip_map::dump(converted_asset);
		}
	}
}
