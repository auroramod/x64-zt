#include <std_include.hpp>

#include "../../include.hpp"
#include "effect_techset.hpp"
#include "slots.hpp"

namespace zonetool::iw7::converter::h1::techset::native
{
	namespace
	{
		namespace target = zonetool::h1;

		std::int32_t first_lit_slot(const MaterialTechniqueSet* asset, const std::int32_t begin)
		{
			for (auto slot = begin + TECHNIQUE_LIT; slot < begin + TECHNIQUE_THERMAL; slot++)
			{
				if (find_technique(asset, slot))
				{
					return slot;
				}
			}

			return -1;
		}
	}

	const MaterialTechnique* find_technique(const MaterialTechniqueSet* asset, const std::int32_t slot)
	{
		if (slot < 0 || slot >= TECHNIQUE_COUNT)
		{
			return nullptr;
		}

		const auto word = slot >> 6;
		const auto bit = 1ull << (slot & TECHNIQUE_MASK);
		if (!(asset->techniqueMask[word] & bit))
		{
			return nullptr;
		}

		auto index = std::popcount(asset->techniqueMask[word] & (bit - 1));
		for (auto i = 0; i < word; i++)
		{
			index += std::popcount(asset->techniqueMask[i]);
		}

		return asset->techniques[index];
	}

	bool is_lit_slot(const std::int32_t h1_slot)
	{
		const auto slot = h1_slot % target::TECHNIQUE_INSTANCED_BEGIN;
		return slot >= target::TECHNIQUE_LIT && slot <= target::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_DFOG;
	}

	std::optional<light_type> get_light_type(const std::int32_t h1_slot)
	{
		switch (h1_slot % target::TECHNIQUE_INSTANCED_BEGIN)
		{
		case target::TECHNIQUE_LIGHT_OMNI:
		case target::TECHNIQUE_LIGHT_OMNI_DFOG:
			return light_type::omni;
		case target::TECHNIQUE_LIGHT_SPOT:
		case target::TECHNIQUE_LIGHT_SPOT_DFOG:
			return light_type::spot;
		case target::TECHNIQUE_LIGHT_SPOT_SHADOW:
		case target::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS:
		case target::TECHNIQUE_LIGHT_SPOT_SHADOW_DFOG:
		case target::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS_DFOG:
			return light_type::spot_shadow;
		default:
			return {};
		}
	}

	std::int32_t find_source_slot(const MaterialTechniqueSet* asset, const std::int32_t h1_slot)
	{
		if (get_effect_type(asset) != effect_type::none)
		{
			return find_effect_slot(asset, h1_slot);
		}

		auto begin = 0;
		if (h1_slot >= target::TECHNIQUE_NO_DISPLACEMENT_BEGIN)
		{
			begin = TECHNIQUE_NO_DISPLACEMENT_DEPTH_PREPASS;
		}
		else if (h1_slot >= target::TECHNIQUE_INSTANCED_BEGIN)
		{
			return -1;
		}

		if (is_lit_slot(h1_slot) || get_light_type(h1_slot))
		{
			return first_lit_slot(asset, begin);
		}

		auto slot = -1;
		switch (h1_slot % target::TECHNIQUE_INSTANCED_BEGIN)
		{
		case target::TECHNIQUE_ZPREPASS:
			slot = TECHNIQUE_DEPTH_PREPASS;
			break;
		case target::TECHNIQUE_BUILD_SHADOWMAP_DEPTH:
			slot = TECHNIQUE_BUILD_SHADOWMAP_DEPTH;
			break;
		case target::TECHNIQUE_BUILD_SHADOWMAP_COLOR:
			slot = TECHNIQUE_BUILD_SHADOWMAP_COLOR;
			break;
		case target::TECHNIQUE_UNLIT:
			slot = TECHNIQUE_UNLIT;
			break;
		case target::TECHNIQUE_EMISSIVE:
		case target::TECHNIQUE_EMISSIVE_DFOG:
		case target::TECHNIQUE_EMISSIVE_SHADOW:
		case target::TECHNIQUE_EMISSIVE_SHADOW_DFOG:
			slot = TECHNIQUE_EMISSIVE;
			break;
		case target::TECHNIQUE_THERMAL:
			slot = TECHNIQUE_THERMAL;
			break;
		default:
			return -1;
		}

		return find_technique(asset, begin + slot) ? begin + slot : -1;
	}
}
