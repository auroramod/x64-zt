#pragma once

namespace zonetool::jup::converter::t10::fxworld
{
	void dump(FxWorld* asset);
	void dump(FxWorldTransientZone* asset);
	void dump(GlassWorld* asset);
	void dump(WaterSystem* asset);
	void dump(WaterVis* asset);
	void dump(ParticleSystemDef* asset);
	zonetool::t10::ParticleSystemDef* reference(const ParticleSystemDef* asset, utils::memory::allocator& allocator);
	void dump_missing_jup_effects();
}
