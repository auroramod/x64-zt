#include <std_include.hpp>

#include "../include.hpp"
#include "volumetricheightmap.hpp"

namespace zonetool::jup::converter::t10::volumetricheightmap
{
	namespace target = zonetool::t10;

	void dump(const VolumetricHeightmap* asset)
	{
		utils::memory::allocator allocator;
		const auto convert_image = [&](const GfxImage* image)
		{
			return image ? name_reference<target::GfxImage>(image->name.value, allocator) : nullptr;
		};

		target::VolumetricHeightmap converted{};
		converted.name.value = asset->name.value;
		converted.images[0] = convert_image(asset->images[0]);
		converted.images[1] = convert_image(asset->images[2]);

		std::memcpy(converted.color, asset->color, sizeof(converted.color));
		converted.colorIntensity = 1.0f;
		converted.density = asset->density;
		converted.unknown4C = asset->unknown24;
		converted.unknown50 = asset->unknown28;
		converted.unknown54 = 1.0f;
		converted.unknown58 = 1.0f;
		converted.unknown91 = asset->unknown38;

		converted.noise = true;
		for (auto i = 0; i < 3; i++)
		{
			converted.noiseSize[i] = 300.0f; // JUP dvar default
			converted.noiseDirection[i] = 1.0f;
		}
		converted.noiseSpeed = 0.5f; // JUP dvar default

		target::volumetric_heightmap::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VOLUMETRICHEIGHTMAP),
			target::get_asset_name(target::ASSET_TYPE_VOLUMETRICHEIGHTMAP, &converted));
	}
}
