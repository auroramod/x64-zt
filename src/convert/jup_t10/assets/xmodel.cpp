#include <std_include.hpp>

#include "../include.hpp"
#include "material.hpp"
#include "physics.hpp"
#include "xmodel.hpp"
#include "xsurface.hpp"

#include <zone/script_strings.hpp>

namespace zonetool::jup::converter::t10::xmodel
{
	namespace
	{
		namespace target = zonetool::t10;

		std::unordered_set<std::uint64_t> requested_models;

		constexpr const char* shared_bone_names[]
		{
			"TAG_ACCESSORY_RIGHT", "TAG_WEAPON_LEFT", "body_animate_jnt", "j_ankle_le", "j_ankle_ri", "j_bag_center", "j_bag_left",
			"j_bag_right", "j_ball_le", "j_ball_ri", "j_chest", "j_clavicle_le", "j_clavicle_ri", "j_elbow_le", "j_elbow_ri",
			"j_elevator_door_ext_left", "j_elevator_door_ext_right", "j_gun", "j_gun_adjust", "j_gun_adjust_le", "j_head", "j_head_end",
			"j_helmet", "j_hip_le", "j_hip_ri", "j_index_le_1", "j_index_le_2", "j_index_le_3", "j_index_ri_1", "j_index_ri_2",
			"j_index_ri_3", "j_knee_le", "j_knee_ri", "j_l_handle_strap", "j_l_handle_strap1", "j_l_handle_strap2", "j_l_handle_strap3",
			"j_l_handle_strap4", "j_l_handle_strap5", "j_l_handle_strap6", "j_l_handle_strap7", "j_mainroot", "j_master",
			"j_metaindex_le_1", "j_metaindex_ri_1", "j_metamid_le_1", "j_metamid_ri_1", "j_metapinky_le_1", "j_metapinky_ri_1",
			"j_metaring_le_1", "j_metaring_ri_1", "j_mid_le_1", "j_mid_le_2", "j_mid_le_3", "j_mid_ri_1", "j_mid_ri_2", "j_mid_ri_3",
			"j_neck", "j_pinky_le_1", "j_pinky_le_2", "j_pinky_le_3", "j_pinky_ri_1", "j_pinky_ri_2", "j_pinky_ri_3", "j_r_handle_strap",
			"j_r_handle_strap1", "j_r_handle_strap2", "j_r_handle_strap3", "j_r_handle_strap4", "j_r_handle_strap5", "j_r_handle_strap6",
			"j_r_handle_strap7", "j_ring_le_1", "j_ring_le_2", "j_ring_le_3", "j_ring_ri_1", "j_ring_ri_2", "j_ring_ri_3", "j_shield_le",
			"j_shield_ri", "j_shoulder_le", "j_shoulder_ri", "j_spine4", "j_spinelower", "j_spineupper", "j_thumb_le_1", "j_thumb_le_2",
			"j_thumb_le_3", "j_thumb_ri_1", "j_thumb_ri_2", "j_thumb_ri_3", "j_wrist_le", "j_wrist_ri", "j_wristfronttwist1_le",
			"main_rotor_jnt",
			"origin_animate_jnt", "side_door_l_jnt", "side_door_r_jnt", "tag_accessory_left", "tag_camera", "tag_camera_scripted",
			"tag_flash", "tag_ik_foot_loc_le", "tag_ik_foot_loc_ri", "tag_inhand", "tag_origin_animate", "tag_player", "tag_sync",
			"tag_weapon_right",
		};

		const std::unordered_map<std::uint32_t, std::string>& known_bone_names()
		{
			static auto next_id = 1u;
			static auto names = []
			{
				std::unordered_map<std::uint32_t, std::string> result;
				for (const auto* name : shared_bone_names)
				{
					result.try_emplace(bone_hash_32(name), name);
				}

				for (auto i = 1u; i <= 200; i++)
				{
					const auto name = std::format("j_rope_{}", i);
					result.try_emplace(bone_hash_32(name), name);
				}

				result.try_emplace(bone_hash_32("tag_origin"), "tag_origin");
				return result;
			}();

			for (const auto* string = SL_ConvertToString(next_id); string; string = SL_ConvertToString(++next_id))
			{
				names.try_emplace(bone_hash_32(string), string);
			}
			return names;
		}

		template <typename T>
		T* copy_array(const T* source, const std::size_t count, utils::memory::allocator& allocator)
		{
			if (!source || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<T>(count);
			std::memcpy(result, source, count * sizeof(T));
			return result;
		}

		target::XModelSkeleton* convert_skeleton(const std::string& name, const XModelSkeleton* skeleton, utils::memory::allocator& allocator)
		{
			if (!skeleton)
			{
				return nullptr;
			}

			const auto bone_count = skeleton->numBones + skeleton->numClientBones;
			const auto child_count = bone_count - skeleton->numRootBones;

			const auto result = allocator.allocate<target::XModelSkeleton>();
			result->numBones = skeleton->numBones;
			result->numRootBones = skeleton->numRootBones;
			result->numAimAssistBones = skeleton->numAimAssistBones;
			result->numUnknown48 = skeleton->numUnknown40;
			result->numClientBones = skeleton->numClientBones;

			if (skeleton->numUnknown8)
			{
				ZONETOOL_WARNING("xmodel \"%s\": %u skeleton unknown8 entries have no T10 conversion", name.data(), skeleton->numUnknown8);
			}

			if (skeleton->proceduralBones)
			{
				ZONETOOL_WARNING("xmodel \"%s\": procedural bones have no T10 conversion", name.data());
			}

			if (skeleton->dynamicBones)
			{
				result->dynamicBones = name_reference<target::XAnimDynamicBones>(skeleton->dynamicBones->name.value, allocator);
			}

			auto unresolved = 0u;
			result->aimAssistBones = convert_bone_names(skeleton->aimAssistBones, skeleton->numAimAssistBones, unresolved, allocator);
			result->unknown48 = convert_bone_names(skeleton->unknown40, skeleton->numUnknown40, unresolved, allocator);
			result->parentList = copy_array(skeleton->parentList, child_count, allocator);
			result->quats = copy_array(skeleton->quats, 4 * child_count, allocator);
			result->trans = copy_array(skeleton->trans, 3 * child_count, allocator);
			result->partClassification = copy_array(skeleton->partClassification, skeleton->numBones, allocator);
			result->baseMat = reinterpret_cast<target::DObjAnimMat*>(copy_array(skeleton->baseMat, bone_count, allocator));
			result->boneNames = convert_bone_names(skeleton->boneNames, bone_count, unresolved, allocator);
			result->boneInfo = reinterpret_cast<target::XBoneInfo*>(copy_array(skeleton->boneInfo, bone_count, allocator));

			if (unresolved)
			{
				ZONETOOL_WARNING("xmodel \"%s\": %u bone names have no known string", name.data(), unresolved);
			}

			return result;
		}

		target::XModelPhysics* convert_physics(const std::string& name, const XModelPhysics* physics, utils::memory::allocator& allocator)
		{
			if (!physics)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::XModelPhysics>();
			result->physicsUseCategory = physics->physicsUseCategory;

			if (physics->physicsUseCategory == 4)
			{
				if (physics->ragdollAsset)
				{
					ZONETOOL_WARNING("xmodel \"%s\": ragdoll assets have no T10 conversion", name.data());
				}
			}
			else if (physics->physicsAsset)
			{
				result->physicsAsset = physics::reference(physics->physicsAsset, allocator);
			}

			if (physics->physicsFXShape)
			{
				result->physicsFXShape = name_reference<target::PhysicsFXShape>(physics->physicsFXShape->name.value, allocator);
			}

			if (physics->detailCollision)
			{
				result->detailCollision = physics::reference(physics->detailCollision, allocator);
			}

			if (physics->physicsBoneGraph || physics->numClothAssets || physics->unknown30)
			{
				ZONETOOL_WARNING("xmodel \"%s\": bone graphs, cloth and physics unknown30 have no T10 conversion", name.data());
			}

			return result;
		}

		target::Material** convert_materials(const XModel* asset, utils::memory::allocator& allocator)
		{
			if (!asset->materialHandles || !asset->numsurfs)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::Material*>(asset->numsurfs);
			for (auto i = 0u; i < asset->numsurfs; i++)
			{
				if (asset->materialHandles[i])
				{
					result[i] = name_reference<target::Material>(material::reference_model_material(asset->materialHandles[i]), allocator);
				}
			}

			return result;
		}

		target::XModelLodInfo* convert_lods(const XModel* asset, utils::memory::allocator& allocator)
		{
			if (!asset->lodInfo || !asset->numLods)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::XModelLodInfo>(asset->numLods);
			std::memcpy(result, asset->lodInfo, asset->numLods * sizeof(target::XModelLodInfo));
			for (auto i = 0u; i < asset->numLods; i++)
			{
				result[i].modelSurfs = asset->lodInfo[i].modelSurfs
					? name_reference<target::XModelSurfs>(asset->lodInfo[i].modelSurfs->name.value, allocator)
					: nullptr;
			}

			return result;
		}

		target::XModelDecalVolumesInfo* convert_decal_volumes(const std::string& name, const XModelDecalVolumesInfo* info,
			utils::memory::allocator& allocator)
		{
			if (!info || !info->decalVolumes || !info->numDecalVolumes)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::XModelDecalVolumesInfo>();
			result->numDecalVolumes = info->numDecalVolumes;
			result->decalVolumes = allocator.allocate_array<target::XModelDecalVolume>(info->numDecalVolumes);
			std::memcpy(result->decalVolumes, info->decalVolumes, info->numDecalVolumes * sizeof(target::XModelDecalVolume));
			for (auto i = 0u; i < info->numDecalVolumes; i++)
			{
				const auto& volume = info->decalVolumes[i];
				result->decalVolumes[i].material = volume.material ? name_reference<target::Material>(volume.material->name.value, allocator) : nullptr;
				result->decalVolumes[i].blendMapOverride = nullptr;
				if (volume.blendMapOverride)
				{
					ZONETOOL_WARNING("xmodel \"%s\": decal volume masks have no T10 conversion", name.data());
				}
			}

			return result;
		}

		target::XModelBlendMapInfo* convert_blend_map(const XModelBlendMapInfo* info, utils::memory::allocator& allocator)
		{
			if (!info)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::XModelBlendMapInfo>();
			std::memcpy(result, info, sizeof(target::XModelBlendMapInfo));
			result->unknown8 = copy_array(info->unknown8, info->numVerts, allocator);
			result->blendMapData = copy_array(info->blendMapData, info->numVerts, allocator);
			result->blendMapTriData = copy_array(info->blendMapTriData, info->numTris * info->numVerts, allocator);
			return result;
		}

		void warn_dropped_fields(const std::string& name, const XModel* asset)
		{
			if (asset->reactiveMotionInfo || asset->blendShapeInfo || asset->mdaoVolumes || asset->materialAnimation || asset->unknownD8
				|| asset->numUnknownA0)
			{
				ZONETOOL_WARNING("xmodel \"%s\": reactive motion, blend shapes, MDAO volumes, material animation, unknownA0 and unknownD8 have no T10 conversion",
					name.data());
			}
		}

		void dump_dependencies(const XModel* model)
		{
			for (auto i = 0u; model->materialHandles && i < model->numsurfs; i++)
			{
				if (model->materialHandles[i])
				{
					material::dump(model->materialHandles[i]);
				}
			}

			for (auto i = 0u; model->lodInfo && i < model->numLods; i++)
			{
				if (model->lodInfo[i].modelSurfs)
				{
					xsurface::dump(model->lodInfo[i].modelSurfs);
				}
			}

			if (!model->physics)
			{
				return;
			}

			if (model->physics->physicsUseCategory != 4 && model->physics->physicsAsset)
			{
				physics::dump(model->physics->physicsAsset);
			}

			if (model->physics->physicsFXShape)
			{
				physics::dump(model->physics->physicsFXShape);
			}

			if (model->physics->detailCollision)
			{
				physics::dump(model->physics->detailCollision);
			}
		}
	}

	namespace
	{
		std::uint64_t convert_tag(const scr_string_t tag, unsigned int& unresolved, utils::memory::allocator& allocator)
		{
			const auto hash = static_cast<unsigned int>(tag);
			return hash ? *convert_bone_names(&hash, 1, unresolved, allocator) : 0;
		}

		template <typename T, typename S>
		void convert_attachment(const S& source, T& result, unsigned int& unresolved, utils::memory::allocator& allocator)
		{
			std::memcpy(result.offset, source.offset, sizeof(result.offset));
			std::memcpy(result.rotation, source.rotation, sizeof(result.rotation));
			result.parentTag = convert_tag(source.parentTag, unresolved, allocator);
			result.parentIndex = source.parentIndex;
		}
	}

	std::uint32_t bone_hash_32(const std::string_view name)
	{
		auto hash = 0x811C9DC5u;
		for (const auto c : name)
		{
			hash = (hash ^ static_cast<std::uint8_t>(c)) * 0x01000193u;
		}

		return hash;
	}

	std::uint64_t bone_hash_64(const std::string_view name)
	{
		auto hash = 0xCBF29CE484222325ull;
		for (const auto c : name)
		{
			hash = (hash ^ static_cast<std::uint8_t>(c)) * 0x100000001B3ull;
		}

		return hash;
	}

	std::uint64_t* convert_bone_names(const unsigned int* names, const std::size_t count, unsigned int& unresolved,
		utils::memory::allocator& allocator)
	{
		if (!names || !count)
		{
			return nullptr;
		}

		const auto result = allocator.allocate_array<std::uint64_t>(count);
		for (auto i = 0u; i < count; i++)
		{
			const auto& known = known_bone_names();
			if (const auto name = known.find(names[i]); name != known.end())
			{
				result[i] = bone_hash_64(name->second);
				continue;
			}

			result[i] = bone_hash_64(std::format("#{:08x}", names[i]));
			unresolved++;
		}

		return result;
	}

	target::XModel* reference(const XModel* asset, utils::memory::allocator& allocator)
	{
		const auto result = allocator.allocate<target::XModel>();
		result->hash.value = asset->hash.value;
		result->name = allocator.duplicate_string(asset->name ? asset->name : xhash_name(asset->hash));
		return result;
	}

	target::XModel* convert(XModel* asset, utils::memory::allocator& allocator)
	{
		const auto result = reference(asset, allocator);
		const std::string name = result->name;
		result->numsurfs = asset->numsurfs;
		result->numLods = asset->numLods;
		result->unknown13 = asset->unknown13;
		result->unknown14 = asset->unknown14;
		result->unknown18 = asset->unknown19;
		result->physicsUseCategory = asset->physicsUseCategory;
		result->unknown1A = asset->unknown1B;
		result->flags = asset->flags;
		result->contents = static_cast<int>(material::convert_contents(static_cast<unsigned int>(asset->contents)));
		result->scale = asset->scale;
		result->radius = asset->radius;
		result->unknown2C = asset->unknown30;
		std::memcpy(&result->bounds, &asset->bounds, sizeof(result->bounds));
		result->unknown48 = asset->unknown4C;
		result->lgvData = asset->lgvData & ~0x04000000u;
		result->unknown50 = asset->unknown54;

		if (asset->noScalePartBits)
		{
			result->noScalePartBits = allocator.allocate_array<unsigned char>(0x20);
			std::memcpy(result->noScalePartBits, asset->noScalePartBits, 0x20);
		}

		result->skeleton = convert_skeleton(name, asset->skeleton, allocator);
		result->physics = convert_physics(name, asset->physics, allocator);
		result->materialHandles = convert_materials(asset, allocator);
		result->lodInfo = convert_lods(asset, allocator);
		result->himipRadiusInvSq = copy_array(asset->himipRadiusInvSq, asset->numsurfs, allocator);
		std::memcpy(result->unknownB0, asset->unknownB8, sizeof(result->unknownB0));
		result->decalVolumesInfo = convert_decal_volumes(name, asset->decalVolumesInfo, allocator);
		result->blendMapInfo = convert_blend_map(asset->blendMapInfo, allocator);

		result->scriptableMoverDef = asset->scriptableMoverDef
			? name_reference<target::ScriptableDef>(asset->scriptableMoverDef->name.value, allocator) : nullptr;

		warn_dropped_fields(name, asset);
		return result;
	}

	void dump(const XCompositeModelDef* asset)
	{
		utils::memory::allocator allocator;
		unsigned int unresolved{};
		target::XCompositeModelDef result{};
		result.name.value = asset->name.value;
		result.unknown8 = asset->unknown8;

		if (asset->submodels)
		{
			const std::span submodels(asset->submodels, 16);
			const auto last = std::ranges::find_if(submodels.rbegin(), submodels.rend(), [](const auto& submodel) { return submodel.model != nullptr; });
			result.numSubmodels = static_cast<unsigned short>(std::distance(last, submodels.rend()));
			result.submodels = allocator.allocate_array<target::XCompositeSubmodel>(result.numSubmodels);
			for (auto i = 0u; i < result.numSubmodels; i++)
			{
				convert_attachment(submodels[i], result.submodels[i], unresolved, allocator);
				result.submodels[i].modelHash = submodels[i].modelHash;
				result.submodels[i].unknown34 = submodels[i].unknown2C;
				result.submodels[i].model = submodels[i].model ? reference(submodels[i].model, allocator) : nullptr;
			}
		}

		if (asset->parts)
		{
			result.numParts = static_cast<unsigned short>(asset->numParts);
			result.parts = allocator.allocate_array<target::XCompositeModelPart>(result.numParts);
			for (auto i = 0u; i < result.numParts; i++)
			{
				convert_attachment(asset->parts[i], result.parts[i], unresolved, allocator);
				result.parts[i].model = asset->parts[i].model ? reference(asset->parts[i].model, allocator) : nullptr;
				result.parts[i].isRoot = asset->parts[i].isRoot;
				std::memcpy(result.parts[i].unknown31, asset->parts[i].unknown2D, sizeof(asset->parts[i].unknown2D));
			}
		}

		if (asset->subCompositeModels)
		{
			constexpr auto count = 10u;
			result.subCompositeModels = allocator.allocate_array<target::XCompositeSubCompositeModel>(count);
			for (auto i = 0u; i < count; i++)
			{
				const auto& source = asset->subCompositeModels[i];
				auto& composite = result.subCompositeModels[i];
				convert_attachment(source, composite, unresolved, allocator);
				composite.modelHash = source.modelHash;
				composite.unknown34 = source.unknown2C;
				composite.compositeModel = source.compositeModel
					? name_reference<target::XCompositeModelDef>(source.compositeModel->name.value, allocator) : nullptr;
			}
		}

		const auto name = target::get_asset_name(target::ASSET_TYPE_XCOMPOSITEMODEL, &result);
		if (unresolved)
		{
			ZONETOOL_WARNING("xcompositemodel \"%s\": %u tag names have no known string", name.data(), unresolved);
		}

		target::composite_model::dump(&result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_XCOMPOSITEMODEL), name);
	}

	void dump(XModel* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		target::xmodel::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_XMODEL), target::get_asset_name(target::ASSET_TYPE_XMODEL, converted));
	}

	void request_source_model(const std::string_view name)
	{
		requested_models.emplace(bare_hash(zonetool::jup::xhash(name).value));
	}

	void dump_requested_models()
	{
		db_enum_assets(ASSET_TYPE_XMODEL, [](void* header)
		{
			requested_models.erase(bare_hash(static_cast<const XModel*>(header)->hash.value));
		});

		visit_common_assets(ASSET_TYPE_XMODEL, [] { return requested_models.empty(); }, [](void* header)
		{
			auto* model = static_cast<XModel*>(header);
			if (requested_models.erase(bare_hash(model->hash.value)))
			{
				ZONETOOL_INFO("xmodel \"%s\" comes from a JUP common zone", xhash_name(model->hash).data());
				dump_dependencies(model);
				dump(model);
			}
		});

		for (const auto name : requested_models)
		{
			ZONETOOL_WARNING("JUP xmodel hash_%016llx was not found in common zones", name);
		}

		requested_models.clear();
	}
}
