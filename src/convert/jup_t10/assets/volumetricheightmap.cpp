#include <std_include.hpp>

#include "../include.hpp"
#include "hwconfig.hpp"
#include "volumetricheightmap.hpp"

namespace zonetool::jup::converter::t10::volumetricheightmap
{
	namespace target = zonetool::t10;

	namespace
	{
		void read_dvar(vec3_t& result, const std::uint64_t dvar)
		{
			const auto values = hwconfig::get_source_dvar(dvar);
			for (auto i = 0; i < 3; i++)
			{
				result[i] = values.size() == 3 ? values[i] : values.at(0);
			}
		}
	}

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
		read_dvar(converted.noiseSize, 0x16A28DAE4D06CB5F);
		read_dvar(converted.noiseDirection, 0x3B399A1604643DEC);
		converted.noiseSpeed = hwconfig::get_source_dvar(0x81B9A5D52E0BE6AC).at(0);
		converted.phaseG = hwconfig::get_source_dvar(0xA04DD064784D0939).at(0);

		target::volumetric_heightmap::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_VOLUMETRICHEIGHTMAP),
			target::get_asset_name(target::ASSET_TYPE_VOLUMETRICHEIGHTMAP, &converted));
	}
}
