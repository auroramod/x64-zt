#pragma once
#include "../iw9.hpp"

namespace zonetool::iw9
{
	class weapon : public asset_interface
	{
	private:
		std::string name_;
		WeaponCompleteDef* asset_ = nullptr;
		script_string_map script_strings_;

	public:
		WeaponCompleteDef* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;
		void prepare(zone_buffer* buf, zone_memory* mem) override;
		void load_depending(zone_base* zone) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		static void read(zone_reader& reader, WeaponCompleteDef* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(WeaponCompleteDef* asset);
	};

	class weapon_attachment : public walked_asset<weapon_attachment, WeaponAttachment, ASSET_TYPE_ATTACHMENT>
	{
	public:
		static constexpr auto folder = "attachment";
		static constexpr auto extension = ".attachmentb";

		template <typename Walk>
		static void walk(Walk walk, WeaponAttachment& asset);
	};

	extern template class walked_asset<weapon_attachment, WeaponAttachment, ASSET_TYPE_ATTACHMENT>;

	class vfx_package : public walked_asset<vfx_package, WeaponVFXPackage, ASSET_TYPE_VFX_PACKAGE>
	{
	public:
		static constexpr auto folder = "vfxpkg";
		static constexpr auto extension = ".vfxpkgb";

		template <typename Walk>
		static void walk(Walk walk, WeaponVFXPackage& asset);
	};

	extern template class walked_asset<vfx_package, WeaponVFXPackage, ASSET_TYPE_VFX_PACKAGE>;

	class weapon_accuracy : public walked_asset<weapon_accuracy, WeaponAccuracyDef, ASSET_TYPE_WEAPONACCURACY>
	{
	public:
		static constexpr auto folder = "weaponaccuracy";
		static constexpr auto extension = ".weaponaccuracyb";

		template <typename Walk>
		static void walk(Walk walk, WeaponAccuracyDef& asset);
	};

	extern template class walked_asset<weapon_accuracy, WeaponAccuracyDef, ASSET_TYPE_WEAPONACCURACY>;

	class trigger_effect : public walked_asset<trigger_effect, TriggerEffect, ASSET_TYPE_TRIGGEREFFECT>
	{
	public:
		static constexpr auto folder = "triggereffect";
		static constexpr auto extension = ".triggereffectb";

		template <typename Walk>
		static void walk(Walk walk, TriggerEffect& asset);
	};

	extern template class walked_asset<trigger_effect, TriggerEffect, ASSET_TYPE_TRIGGEREFFECT>;

	class attachment_blueprint : public walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>
	{
	public:
		static constexpr auto folder = "attachmentblueprint";
		static constexpr auto extension = ".attachmentblueprintb";

		template <typename Walk>
		static void walk(Walk walk, AttachmentBlueprint& asset);
	};

	extern template class walked_asset<attachment_blueprint, AttachmentBlueprint, ASSET_TYPE_ATTACHMENTBLUEPRINT>;

	class weapon_blueprint : public walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>
	{
	public:
		static constexpr auto folder = "weaponblueprint";
		static constexpr auto extension = ".weaponblueprintb";

		template <typename Walk>
		static void walk(Walk walk, WeaponBlueprint& asset);
	};

	extern template class walked_asset<weapon_blueprint, WeaponBlueprint, ASSET_TYPE_WEAPONBLUEPRINT>;
}
