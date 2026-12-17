#include <std_include.hpp>
#include "../include.hpp"
#include "xmodel.hpp"

#include <iw6/assets/xmodel.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace xmodel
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
				convert(zonetool::iw5::CSurfaceFlags::SURF_FLAG_OPAQUEGLASS, zonetool::iw6::CSurfaceFlags::SURF_FLAG_DEFAULT);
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

		zonetool::iw6::XModel* GenerateIW6Model(XModel* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 XModel structure
			auto* iw6_asset = mem.allocate<zonetool::iw6::XModel>();

			iw6_asset->name = asset->name.get();
			iw6_asset->numBones = asset->numBones;
			iw6_asset->numRootBones = asset->numRootBones;
			iw6_asset->numsurfs = asset->numsurfs;
			iw6_asset->numReactiveMotionParts = 0;
			//iw6_asset->__pad0[0] = asset->lodRampType; // maybe wrong
			iw6_asset->scale = asset->scale;
			memcpy(&iw6_asset->noScalePartBits, &asset->noScalePartBits, sizeof(asset->noScalePartBits));

			iw6_asset->boneNames = mem.allocate_array<zonetool::iw6::scr_string_t>(asset->numBones);
			for (auto i = 0; i < asset->numBones; i++)
			{
				iw6_asset->boneNames[i] = static_cast<zonetool::iw6::scr_string_t>(asset->boneNames[i]);
			}

			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->parentList, asset->parentList);
			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->tagAngles, asset->quats);
			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->tagPositions, asset->trans);
			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->partClassification, asset->partClassification);
			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->baseMat, asset->baseMat);
			iw6_asset->reactiveMotionParts = nullptr;

			iw6_asset->materialHandles = mem.allocate_array<zonetool::iw6::Material*>(asset->numsurfs);
			for (auto i = 0; i < asset->numsurfs; i++)
			{
				if (asset->materialHandles[i])
				{
					iw6_asset->materialHandles[i] = mem.allocate<zonetool::iw6::Material>();
					iw6_asset->materialHandles[i]->name = mem.duplicate_string(asset->materialHandles[i]->info.name.get());
				}
			}

			for (auto i = 0; i < 6; i++)
			{
				iw6_asset->lodInfo[i].dist = 1000000.0f;
			}

			// level of detail data
			for (auto i = 0; i < asset->numLods; i++)
			{
				iw6_asset->lodInfo[i].dist = asset->lodInfo[i].dist;
				iw6_asset->lodInfo[i].numsurfs = asset->lodInfo[i].numsurfs;
				iw6_asset->lodInfo[i].surfIndex = asset->lodInfo[i].surfIndex;
				iw6_asset->lodInfo[i].modelSurfs = mem.allocate_array<zonetool::iw6::XModelSurfs>(asset->lodInfo[i].numsurfs);
				iw6_asset->lodInfo[i].modelSurfs->name = mem.duplicate_string(asset->lodInfo[i].modelSurfs->name.get());
				memcpy(&iw6_asset->lodInfo[i].partBits, &asset->lodInfo[i].partBits, sizeof(asset->lodInfo[i].partBits));
			}

			iw6_asset->maxLoadedLod = asset->maxLoadedLod;
			iw6_asset->numLods = asset->numLods;
			iw6_asset->collLod = asset->collLod;
			iw6_asset->flags = asset->flags;

			iw6_asset->numCollSurfs = asset->numCollSurfs;
			iw6_asset->collSurfs = mem.allocate_array<zonetool::iw6::XModelCollSurf_s>(asset->numCollSurfs);
			for (auto i = 0; i < asset->numCollSurfs; i++)
			{
				memcpy(&iw6_asset->collSurfs[i].bounds, &asset->collSurfs[i].bounds, sizeof(float[2][3]));

				iw6_asset->collSurfs[i].boneIdx = asset->collSurfs[i].boneIdx;
				iw6_asset->collSurfs[i].contents = asset->collSurfs[i].contents;
				iw6_asset->collSurfs[i].surfFlags = convert_surf_flags(asset->collSurfs[i].surfFlags);
			}

			iw6_asset->contents = asset->contents;

			REINTERPRET_CAST_SAFE_TO_FROM(iw6_asset->boneInfo, asset->boneInfo);

			iw6_asset->radius = asset->radius;
			memcpy(&iw6_asset->bounds, &asset->bounds, sizeof(asset->bounds));
			iw6_asset->memUsage = asset->memUsage;

			if (asset->physPreset)
			{
				iw6_asset->physPreset = mem.allocate<zonetool::iw6::PhysPreset>();
				iw6_asset->physPreset->name = mem.duplicate_string(asset->physPreset->name.get());
			}

			if (asset->physCollmap)
			{
				iw6_asset->physCollmap = mem.allocate<zonetool::iw6::PhysCollmap>();
				iw6_asset->physCollmap->name = mem.duplicate_string(asset->physCollmap->name.get());
			}

			// idk
			iw6_asset->invHighMipRadius = mem.allocate_array<unsigned short>(asset->numsurfs);
			for (unsigned char i = 0; i < asset->numsurfs; i++)
			{
				iw6_asset->invHighMipRadius[i] = 0xFFFF;
			}

			iw6_asset->quantization = 0.0f; //1.0f;

			return iw6_asset;
		}

		zonetool::iw6::XModel* convert(XModel* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 model
			return GenerateIW6Model(asset, allocator);
		}

		void dump(XModel* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::xmodel::dump(converted_asset);
		}
	}
}
