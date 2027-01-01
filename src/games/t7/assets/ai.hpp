#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class xmodel_alias
	{
	public:
		static void read(auto& reader, XModelAlias* asset);
	};

	class destructibledef
	{
	public:
		static void read(auto& reader, DestructibleDef* asset);
	};

	class character
	{
	public:
		static void read(auto& reader, Character* asset);
	};

	class aimtable
	{
	public:
		static void read(auto& reader, AimTable* asset);
	};

	class anim_selector_table_set
	{
	public:
		static void read(auto& reader, AnimSelectorTableSet* asset);
	};

	class anim_mapping_table
	{
	public:
		static void read(auto& reader, AnimMappingTable* asset);
	};

	class anim_state_machine
	{
	public:
		static void read(auto& reader, AnimStateMachine* asset);
	};

	class behavior_state_machine
	{
	public:
		static void read(auto& reader, BehaviorStateMachine* asset);
	};

	class behavior_tree
	{
	public:
		static void read(auto& reader, BehaviorTree* asset);
	};

	class aitype
	{
	public:
		static void read(auto& reader, AIType* asset);
	};

	class attachment_cosmetic_variant
	{
	public:
		static void read(auto& reader, AttachmentCosmeticVariant* asset);
	};

	class navmesh
	{
	public:
		static void read(auto& reader, NavMeshData* asset);
	};

	class navvolume
	{
	public:
		static void read(auto& reader, NavVolume* asset);
	};

	class shared_weapon_sounds
	{
	public:
		static void read(auto& reader, SharedWeaponSounds* asset);
	};

	class tagfx
	{
	public:
		static void read(auto& reader, TagFxSet* asset);
	};

	class attachment
	{
	public:
		static void read(auto& reader, WeaponAttachment* asset);
	};

	class attachment_unique
	{
	public:
		static void read(auto& reader, WeaponAttachmentUnique* asset);
	};

	class weapon
	{
	public:
		static void read(auto& reader, WeaponVariantDef* asset);
	};
}
