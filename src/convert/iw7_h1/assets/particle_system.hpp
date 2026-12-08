#pragma once

namespace zonetool::iw7::converter::h1::particle_system
{
	void dump(ParticleSystemDef* asset);
	bool dump_used(const std::string& name);
	void finish();
}
