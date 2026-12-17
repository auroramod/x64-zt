#pragma once

namespace zonetool::iw8::converter::backport::material
{
	bool is_ocean_atlas(const Material* asset);
	const char* ocean_normal_atlas(const Material* asset);
	void dump(Material* asset);
	void dump_pending();
}
