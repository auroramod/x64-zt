#include <std_include.hpp>

#include "xmodel.hpp"
#include "material.hpp"
#include "xsurface.hpp"

#include <h1/assets/xmodel.hpp>

#include <shared.hpp>

namespace zonetool::iw8::converter::h1::xmodel
{
	namespace
	{
		namespace target = zonetool::h1;

		const XModelSurfs* find_surfaces(const XModelLodInfo& lod)
		{
			const auto* handle = lod.modelSurfsStaging;
			const auto* surfaces = handle ? static_cast<const XModelSurfs*>(db_find_asset(ASSET_TYPE_XMODEL_SURFS, handle->name)) : nullptr;
			return surfaces && surfaces->surfs ? surfaces : nullptr;
		}

		int get_bone_count(const XModel* asset)
		{
			return asset->numBones + asset->numClientBones;
		}

		bool can_convert(const XModel* asset)
		{
			if (get_bone_count(asset) > std::numeric_limits<unsigned char>::max() || asset->numsurfs > std::numeric_limits<unsigned char>::max())
			{
				ZONETOOL_ERROR("XModel \"%s\" has too many bones (%d) or surfaces (%d) for H1", asset->name, get_bone_count(asset), asset->numsurfs);
				return false;
			}

			for (auto i = 0; i < asset->numLods; i++)
			{
				if (!find_surfaces(asset->lodInfo[i]))
				{
					ZONETOOL_ERROR("XModel \"%s\" has no loaded surfaces for lod %d", asset->name, i);
					return false;
				}
			}

			return asset->numLods > 0;
		}

		bool dump_surfaces(const XModel* asset)
		{
			auto vertex_lighting_index = 0u;
			for (auto i = 0; i < asset->numLods; i++)
			{
				const auto* surfaces = find_surfaces(asset->lodInfo[i]);
				if (!xsurface::dump(surfaces, vertex_lighting_index))
				{
					return false;
				}

				for (const auto& surface : std::span(surfaces->surfs, surfaces->numsurfs))
				{
					vertex_lighting_index += surface.vertCount;
				}
			}

			return true;
		}

		bool is_skinned(const XModel* asset)
		{
			return std::ranges::any_of(std::span(asset->lodInfo, asset->numLods), [](const XModelLodInfo& lod)
			{
				const auto* surfaces = find_surfaces(lod);
				return std::ranges::any_of(std::span(surfaces->surfs, surfaces->numsurfs), [](const XSurface& surface) { return surface.blendVertSize != 0; });
			});
		}

		void convert_bones(const XModel* asset, target::XModel* result, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::XModelAngle) == 4 * sizeof(short));
			static_assert(sizeof(target::XModelTagPos) == 3 * sizeof(float));
			static_assert(sizeof(target::DObjAnimMat) == sizeof(DObjAnimMat));
			static_assert(sizeof(target::XBoneInfo) == sizeof(XBoneInfo));
			static_assert(sizeof(target::scr_string_t) == sizeof(scr_string_t));

			result->numBones = static_cast<unsigned char>(get_bone_count(asset));
			result->numRootBones = asset->numRootBones;
			result->boneNames = reinterpret_cast<target::scr_string_t*>(asset->boneNames);
			result->parentList = asset->parentList;
			result->tagAngles = reinterpret_cast<target::XModelAngle*>(asset->quats);
			result->tagPositions = reinterpret_cast<target::XModelTagPos*>(asset->trans);
			result->baseMat = reinterpret_cast<target::DObjAnimMat*>(asset->baseMat);
			result->boneInfo = reinterpret_cast<target::XBoneInfo*>(asset->boneInfo);
			if (asset->partClassification)
			{
				result->partClassification = allocator.allocate_array<unsigned char>(result->numBones);
				std::memcpy(result->partClassification, asset->partClassification, asset->numBones);
			}
		}

		void convert_materials(const XModel* asset, target::XModel* result, utils::memory::allocator& allocator)
		{
			result->materialHandles = allocator.allocate_array<target::Material*>(asset->numsurfs);
			result->invHighMipRadius = allocator.allocate_array<unsigned short>(asset->numsurfs);
			for (auto i = 0; i < asset->numsurfs; i++)
			{
				if (const auto* material = asset->materialHandles[i])
				{
					material::dump(material);
					result->materialHandles[i] = allocator.allocate<target::Material>();
					result->materialHandles[i]->name = material->name;
				}

				const auto inv_radius = asset->himipRadiusInvSq ? std::sqrt(asset->himipRadiusInvSq[i]) : 1.0f / std::max(asset->radius, 1.0f);
				result->invHighMipRadius[i] = half_float::float_to_half(inv_radius);
			}
		}

		void convert_lods(const XModel* asset, target::XModel* result, utils::memory::allocator& allocator)
		{
			result->numLods = static_cast<char>(asset->numLods);
			result->collLod = -1;
			for (auto i = 0; i < asset->numLods; i++)
			{
				const auto& lod = asset->lodInfo[i];
				auto& new_lod = result->lodInfo[i];
				new_lod.dist = lod.dist;
				new_lod.numsurfs = lod.numsurfs;
				new_lod.surfIndex = lod.surfIndex;
				std::memcpy(new_lod.partBits, lod.partBits.array, sizeof(new_lod.partBits));
				new_lod.modelSurfs = allocator.allocate<target::XModelSurfs>();
				new_lod.modelSurfs->name = lod.modelSurfsStaging->name;
			}
		}

		target::XModel* convert(const XModel* asset, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate<target::XModel>();
			result->name = asset->name;
			result->numsurfs = static_cast<unsigned char>(asset->numsurfs);
			result->lodRampType = is_skinned(asset) ? target::XMODEL_LOD_RAMP_SKINNED : target::XMODEL_LOD_RAMP_RIGID;
			result->scale = asset->scale;
			result->radius = asset->radius;
			std::memcpy(&result->bounds, &asset->bounds, sizeof(result->bounds));
			std::memcpy(result->noScalePartBits, asset->noScalePartBits, sizeof(result->noScalePartBits));

			convert_bones(asset, result, allocator);
			convert_materials(asset, result, allocator);
			convert_lods(asset, result, allocator);
			return result;
		}
	}

	bool dump(const XModel* asset)
	{
		static std::unordered_map<std::string, bool> dumped;
		const auto [entry, inserted] = dumped.try_emplace(asset->name, false);
		if (!inserted || !can_convert(asset) || !dump_surfaces(asset))
		{
			return entry->second;
		}

		if (asset->physicsAsset || asset->detailCollision)
		{
			ZONETOOL_WARNING("XModel \"%s\" loses its collision", asset->name); // TODO: convert the havok shapes
		}

		utils::memory::allocator allocator;
		target::xmodel::dump(convert(asset, allocator));
		add_csv_row("xmodel", asset->name);
		entry->second = true;
		return true;
	}
}
