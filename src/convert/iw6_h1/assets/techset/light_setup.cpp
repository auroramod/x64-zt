#include <std_include.hpp>

#include "../../include.hpp"
#include "light_setup.hpp"

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		std::uint32_t get_base_type(const std::uint32_t tech_type)
		{
			const auto base = tech_type % (TECHNIQUE_INSTANCED_LIT - TECHNIQUE_LIT);
			return base >= TECHNIQUE_LIT_DFOG && base <= TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_DFOG
				? base - (TECHNIQUE_LIT_DFOG - TECHNIQUE_LIT)
				: base;
		}
	}

	bool is_db_tech(const std::uint32_t tech_type)
	{
		switch (get_base_type(tech_type))
		{
		case TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS:
		case TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS:
		case TECHNIQUE_LIT_DYNAMIC_BRANCHING:
		case TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING:
			return true;
		default:
			return false;
		}
	}

	bool is_sun_tech(const std::uint32_t tech_type)
	{
		switch (get_base_type(tech_type))
		{
		case TECHNIQUE_LIT_DIR:
		case TECHNIQUE_LIT_DIR_SHADOW:
		case TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING:
		case TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS:
			return true;
		default:
		{
			const auto setup = get_light_setup(tech_type);
			return setup && setup->l0 == zonetool::h1::GFX_LIGHT_TYPE_DIR;
		}
		}
	}

	std::optional<light_setup_t> get_light_setup(const std::uint32_t tech_type)
	{
		switch (get_base_type(tech_type))
		{
		case TECHNIQUE_LIT_DIR_SPOT:                                    return light_setup_t{1, 0, 2, 0};
		case TECHNIQUE_LIT_DIR_SPOT_SHADOW:                             return light_setup_t{1, 0, 2, 2};
		case TECHNIQUE_LIT_DIR_OMNI:                                    return light_setup_t{1, 0, 3, 0};
		case TECHNIQUE_LIT_DIR_OMNI_SHADOW:                             return light_setup_t{1, 0, 3, 2};
		case TECHNIQUE_LIT_DIR_SHADOW_SPOT:                             return light_setup_t{1, 1, 2, 0};
		case TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW:                      return light_setup_t{1, 1, 2, 2};
		case TECHNIQUE_LIT_DIR_SHADOW_OMNI:                             return light_setup_t{1, 1, 3, 0};
		case TECHNIQUE_LIT_DIR_SHADOW_OMNI_SHADOW:                      return light_setup_t{1, 1, 3, 2};
		case TECHNIQUE_LIT_SPOT_SPOT:                                   return light_setup_t{2, 0, 2, 0};
		case TECHNIQUE_LIT_SPOT_SPOT_SHADOW:                            return light_setup_t{2, 0, 2, 2};
		case TECHNIQUE_LIT_SPOT_OMNI:                                   return light_setup_t{2, 0, 3, 0};
		case TECHNIQUE_LIT_SPOT_OMNI_SHADOW:                            return light_setup_t{2, 0, 3, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_SPOT:                            return light_setup_t{2, 2, 2, 0};
		case TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW:                     return light_setup_t{2, 2, 2, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_OMNI:                            return light_setup_t{2, 2, 3, 0};
		case TECHNIQUE_LIT_SPOT_SHADOW_OMNI_SHADOW:                     return light_setup_t{2, 2, 3, 2};
		case TECHNIQUE_LIT_OMNI_OMNI:                                   return light_setup_t{3, 0, 3, 0};
		case TECHNIQUE_LIT_OMNI_OMNI_SHADOW:                            return light_setup_t{3, 0, 3, 2};
		case TECHNIQUE_LIT_OMNI_SHADOW_OMNI:                            return light_setup_t{3, 2, 3, 0};
		case TECHNIQUE_LIT_OMNI_SHADOW_OMNI_SHADOW:                     return light_setup_t{3, 2, 3, 2};
		case TECHNIQUE_LIT_DIR_SPOT_SHADOW_CUCOLORIS:                   return light_setup_t{1, 0, 2, 2};
		case TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW_CUCOLORIS:            return light_setup_t{1, 1, 2, 2};
		case TECHNIQUE_LIT_SPOT_SPOT_SHADOW_CUCOLORIS:                  return light_setup_t{2, 0, 2, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW_CUCOLORIS:           return light_setup_t{2, 2, 2, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT:                  return light_setup_t{2, 2, 2, 0};
		case TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW:           return light_setup_t{2, 2, 2, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW_CUCOLORIS: return light_setup_t{2, 2, 2, 2};
		case TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI:                  return light_setup_t{2, 2, 3, 0};
		case TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI_SHADOW:           return light_setup_t{2, 2, 3, 2};
		default:
			return {};
		}
	}
}
