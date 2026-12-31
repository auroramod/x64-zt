#pragma once

#include "../../h1_iw7/assets/material.hpp"

namespace zonetool::iw6::converter::iw7::material
{
	bool dump(const char* name);
	bool dump_effect(const char* name, const zonetool::h1::converter::iw7::material::effect_use& use, const char* output_name);
	bool is_effect(const Material* asset);
	bool keeps_vertex_layers(const char* name);
	bool reads_vertex_light(const char* name);
	void finish();
}
