#include <std_include.hpp>

#include "../include.hpp"
#include "volumetriccloud.hpp"

namespace zonetool::jup::converter::t10::volumetriccloud
{
	namespace target = zonetool::t10;

	void dump(const VolumetricCloud* asset)
	{
		utils::memory::allocator allocator;
		target::VolumetricCloud converted{};
		converted.name.value = asset->name.value;
		for (auto i = 0u; i < std::size(asset->images); i++)
		{
			converted.images[i] = asset->images[i]
				? name_reference<target::GfxImage>(asset->images[i]->name.value, allocator) : nullptr;
		}

		std::memcpy(converted.unknown20, asset->unknown20, sizeof(converted.unknown20));
		std::memcpy(converted.scrollVelocity, asset->scrollVelocity, sizeof(converted.scrollVelocity));
		std::memcpy(converted.boxMin, asset->boxMin, sizeof(converted.boxMin));
		std::memcpy(converted.boxSize, asset->boxSize, sizeof(converted.boxSize));
		std::memcpy(converted.unknown5C, asset->unknown50, sizeof(converted.unknown5C));
		converted.scrollScale = asset->scrollScale;
		converted.unknown74 = asset->unknown60;
		converted.unknown78 = asset->unknown64;
		std::memcpy(converted.unknown7C, asset->unknown68, sizeof(converted.unknown7C));
		converted.density = asset->density;
		converted.unknown88 = asset->unknown74;
		converted.unknown8C = asset->unknown78;
		converted.bounded = asset->bounded;

		converted.unknown6C = 1.0f;
		converted.unknown94 = 1.0f;
		converted.unknown98 = 1.0f;

		target::volumetric_cloud::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VOLUMETRICCLOUD),
			target::get_asset_name(target::ASSET_TYPE_VOLUMETRICCLOUD, &converted));
	}

	target::VolumetricCloud* map_reference(utils::memory::allocator& allocator)
	{
		const VolumetricCloud* cloud{};
		db_enum_assets(ASSET_TYPE_VOLUMETRICCLOUD, [&](void* header)
		{
			cloud = cloud ? cloud : static_cast<const VolumetricCloud*>(header);
		});
		return cloud ? name_reference<target::VolumetricCloud>(cloud->name.value, allocator) : nullptr;
	}
}
