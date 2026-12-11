#pragma once

#include "effect_material.hpp"

namespace zonetool::t7
{
	namespace converter::iw7
	{
		namespace particlesystem
		{
			inline constexpr const char* light_def = "light_fx_default";

			struct references
			{
				std::function<std::string(const std::string&)> effect;
				std::function<effect_material::converted(const Material*, const FxElemDef*)> material;
			};

			struct aimed_light
			{
				std::string effect;
				std::string light;
				float origin[3];
				float forward[3];
				float up[3];
			};
			std::vector<aimed_light>& aimed_lights();

			const references& standalone_references();

			zonetool::iw7::ParticleSystemDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator, const references& refs,
				std::vector<zonetool::iw7::ParticleSystemDef*>* children);
			zonetool::iw7::ParticleSystemDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator, const references& refs);
			zonetool::iw7::ParticleSystemDef* convert(FxEffectDef* asset, utils::memory::allocator& allocator);
			void dump(FxEffectDef* asset);
			void dump(FxEffectDef* asset, const references& refs);
		}
	}
}
