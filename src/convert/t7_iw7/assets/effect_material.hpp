#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::effect_material
	{
		enum class shading
		{
			lit,
			emissive_colour,
			emissive_mask,
			distortion,
			cloud,
			additive,
		};

		struct converted
		{
			std::string name;
			shading shade = shading::lit;
			bool old_hdr_scale = false;
			std::uint32_t atlas_slots = 0;
			std::uint32_t atlas_range = 0;
		};

		converted request(const Material* material, const FxElemDef* elem);
		converted request_flare(const NewLensflareDef* flare, std::uint32_t layer);

		std::vector<std::string> requested_materials();

		void write_all();

		void clear();
	}
}
