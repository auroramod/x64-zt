#pragma once

namespace zonetool::iw7::converter::h1::techset::native
{
	enum class light_type
	{
		omni,
		spot,
		spot_shadow,
	};

	const MaterialTechnique* find_technique(const MaterialTechniqueSet* asset, std::int32_t slot);
	std::int32_t find_source_slot(const MaterialTechniqueSet* asset, std::int32_t h1_slot);
	bool is_lit_slot(std::int32_t h1_slot);
	std::optional<light_type> get_light_type(std::int32_t h1_slot);
}
