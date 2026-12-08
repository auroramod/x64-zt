#include <std_include.hpp>

#include "../include.hpp"
#include "xmodel.hpp"
#include "xsurface.hpp"
#include "material.hpp"

#include <h1/assets/xmodel.hpp>

namespace zonetool::iw7::converter::h1::xmodel
{
	namespace
	{
		namespace target = zonetool::h1;

		std::unordered_set<std::string> dumped_models;

		template <typename T>
		T* make_stub(const char* name, utils::memory::allocator& allocator)
		{
			const auto stub = allocator.allocate<T>();
			stub->name = name;
			return stub;
		}

		bool is_skinned(const XModel* asset)
		{
			for (auto i = 0; i < asset->numLods; i++)
			{
				const auto* surfs = asset->lodInfo[i].modelSurfs;
				for (auto j = 0; surfs && surfs->surfs && j < surfs->numsurfs; j++)
				{
					if (surfs->surfs[j].flags & SURF_FLAG_SKINNED)
					{
						return true;
					}
				}
			}

			return false;
		}

		unsigned short convert_flags(const int flags)
		{
			unsigned short result = 0;
			if (flags & XMODEL_FLAG_ANIMATED_VERTS) result |= target::XMODEL_FLAG_ANIMATED_VERTS;
			if (flags & XMODEL_FLAG_REACTIVE_MOTION) result |= target::XMODEL_FLAG_REACTIVEMOTION;
			return result;
		}

		target::XModelCollSurf_s* convert_coll_surfs(const XModel* asset, utils::memory::allocator& allocator)
		{
			if (!asset->collSurfs || !asset->numCollSurfs)
			{
				return nullptr;
			}

			const auto coll_surfs = allocator.allocate_array<target::XModelCollSurf_s>(asset->numCollSurfs);
			for (auto i = 0; i < asset->numCollSurfs; i++)
			{
				auto& surf = coll_surfs[i];
				std::memcpy(&surf.bounds, &asset->collSurfs[i].bounds, sizeof(surf.bounds));
				surf.boneIdx = asset->collSurfs[i].boneIdx;
				surf.contents = asset->collSurfs[i].contents;
				surf.surfFlags = static_cast<int>(convert_surface_flags(asset->collSurfs[i].surfFlags));
			}

			return coll_surfs;
		}

		unsigned short* make_inv_high_mip_radius(const XModel* asset, utils::memory::allocator& allocator)
		{
			if (asset->invHighMipRadius)
			{
				return asset->invHighMipRadius;
			}

			const auto inv_radius = half_float::float_to_half(asset->radius > 0.0f ? 1.0f / asset->radius : 1.0f);
			const auto values = allocator.allocate_array<unsigned short>(asset->numsurfs);
			std::fill_n(values, asset->numsurfs, inv_radius);
			return values;
		}

		int get_lod_count(const XModel* asset)
		{
			auto surf_count = 0;
			for (auto i = 0; i < asset->numLods; i++)
			{
				const auto& lod = asset->lodInfo[i];
				if (lod.surfIndex != surf_count || surf_count + lod.numsurfs > std::numeric_limits<unsigned char>::max())
				{
					return i;
				}

				surf_count += lod.numsurfs;
			}

			return asset->numLods;
		}

		int get_surf_count(const XModel* asset, const int lod_count)
		{
			auto surf_count = 0;
			for (auto i = 0; i < lod_count; i++)
			{
				surf_count += asset->lodInfo[i].numsurfs;
			}

			return surf_count;
		}

		void dump_lod_surfs(const XModel* asset)
		{
			auto vertex_lighting_index = 0u;
			for (auto i = 0; i < get_lod_count(asset); i++)
			{
				const auto* surfs = asset->lodInfo[i].modelSurfs;
				xsurface::dump(surfs, vertex_lighting_index);
				for (auto j = 0; j < surfs->numsurfs; j++)
				{
					vertex_lighting_index += surfs->surfs[j].vertCount;
				}
			}
		}

		target::XModel* convert(const XModel* asset, utils::memory::allocator& allocator)
		{
			const auto bone_count = asset->numBones + asset->numClientBones;
			const auto lod_count = get_lod_count(asset);
			if (bone_count > std::numeric_limits<unsigned char>::max() || !lod_count)
			{
				ZONETOOL_WARNING("XModel \"%s\" has too many bones (%d) or surfaces (%d)", asset->name, bone_count, asset->numsurfs);
				return nullptr;
			}

			if (lod_count < asset->numLods)
			{
				ZONETOOL_WARNING("XModel \"%s\" keeps %d of %d lods, H1 allows 255 surfaces (%d)", asset->name, lod_count, asset->numLods, asset->numsurfs);
			}

			const auto new_asset = allocator.allocate<target::XModel>();
			new_asset->name = asset->name;
			new_asset->numBones = static_cast<unsigned char>(bone_count);
			new_asset->numRootBones = asset->numRootBones;
			new_asset->numsurfs = static_cast<unsigned char>(get_surf_count(asset, lod_count));
			new_asset->numReactiveMotionParts = asset->numReactiveMotionParts;
			new_asset->lodRampType = is_skinned(asset) ? target::XMODEL_LOD_RAMP_SKINNED : target::XMODEL_LOD_RAMP_RIGID;
			new_asset->scale = asset->scale;
			std::memcpy(new_asset->noScalePartBits, asset->noScalePartBits, sizeof(new_asset->noScalePartBits));

			new_asset->boneNames = reinterpret_cast<target::scr_string_t*>(asset->boneNames);
			new_asset->parentList = asset->parentList;
			new_asset->tagAngles = reinterpret_cast<target::XModelAngle*>(asset->tagAngles);
			new_asset->tagPositions = reinterpret_cast<target::XModelTagPos*>(asset->tagPositions);
			new_asset->partClassification = asset->partClassification;
			new_asset->baseMat = reinterpret_cast<target::DObjAnimMat*>(asset->baseMat);
			new_asset->reactiveMotionParts = reinterpret_cast<target::ReactiveMotionModelPart*>(asset->reactiveMotionParts);
			new_asset->reactiveMotionTweaks = reinterpret_cast<target::ReactiveMotionModelTweaks*>(asset->reactiveMotionTweaks);
			new_asset->reactiveMotionLOD = asset->numReactiveMotionParts ? 6 : 0;

			new_asset->materialHandles = allocator.allocate_array<target::Material*>(new_asset->numsurfs);
			for (auto i = 0; i < new_asset->numsurfs; i++)
			{
				const auto material = asset->materialHandles ? asset->materialHandles[i] : nullptr;
				new_asset->materialHandles[i] = make_stub<target::Material>(material ? material->name : "$default", allocator);
			}

			for (auto i = 0; i < lod_count; i++)
			{
				const auto& lod = asset->lodInfo[i];
				auto& new_lod = new_asset->lodInfo[i];
				new_lod.dist = lod.dist;
				new_lod.numsurfs = lod.numsurfs;
				new_lod.surfIndex = lod.surfIndex;
				std::memcpy(new_lod.partBits, lod.partBits, sizeof(new_lod.partBits));
				new_lod.modelSurfs = make_stub<target::XModelSurfs>(lod.modelSurfs->name, allocator);
			}

			new_asset->lodInfo[lod_count - 1].dist = asset->lodInfo[asset->numLods - 1].dist; // cull distance (XModelGetLodForDist 0x140531FF0)
			new_asset->numLods = static_cast<char>(lod_count);
			new_asset->collLod = static_cast<char>(asset->collLod >= lod_count && asset->collLod < asset->numLods ? lod_count - 1 : asset->collLod);
			new_asset->flags = convert_flags(asset->flags);
			new_asset->numCollSurfs = asset->numCollSurfs;
			new_asset->collSurfs = convert_coll_surfs(asset, allocator);
			new_asset->contents = asset->contents;
			new_asset->boneInfo = reinterpret_cast<target::XBoneInfo*>(asset->boneInfo);
			new_asset->radius = asset->radius;
			std::memcpy(&new_asset->bounds, &asset->bounds, sizeof(new_asset->bounds));
			new_asset->invHighMipRadius = make_inv_high_mip_radius(asset, allocator);
			new_asset->memUsage = asset->memUsage;

			return new_asset;
		}
	}

	void dump(XModel* asset)
	{
		if (dumped_models.contains(asset->name))
		{
			return;
		}

		const auto lod_count = get_lod_count(asset);
		for (auto i = 0; i < lod_count; i++)
		{
			const auto* surfs = asset->lodInfo[i].modelSurfs;
			if (!surfs || !surfs->surfs)
			{
				ZONETOOL_WARNING("XModel \"%s\" has lod %d surfs that are not loaded", asset->name, i);
				return;
			}
		}

		dumped_models.insert(asset->name);
		for (auto i = 0; asset->materialHandles && i < get_surf_count(asset, lod_count); i++)
		{
			if (asset->materialHandles[i])
			{
				material::dump_used(asset->materialHandles[i]->name);
			}
		}

		dump_lod_surfs(asset);
		utils::memory::allocator allocator;
		if (const auto converted = convert(asset, allocator))
		{
			target::xmodel::dump(converted);
			add_csv_row("xmodel", asset->name);
		}
	}

	void dump_used(const std::string& name)
	{
		if (dumped_models.contains(name))
		{
			return;
		}

		if (const auto asset = static_cast<XModel*>(db_find_asset(ASSET_TYPE_XMODEL, name)))
		{
			dump(asset);
			return;
		}

		ZONETOOL_WARNING("XModel \"%s\" is not loaded", name.data());
	}

	bool is_dumped(const std::string& name)
	{
		return dumped_models.contains(name);
	}
}
