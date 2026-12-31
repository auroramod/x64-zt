#pragma once

#include "stage.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	struct scene_light_output
	{
		std::uint32_t register_; // xy: effect lightmap coords, z: share
		std::uint32_t index; // of the TEXCOORD semantic
	};

	scene_light_output add_scene_light(shader_stage& vertex);
	void convert_scene_light(shader_stage& pixel, const scene_light_output& light);
	void convert_quad_inputs(shader_stage& stage);
	void convert_frame_blend(shader_stage& stage);
	void convert_scene_depth(shader_stage& stage, std::uint32_t screen_input);
}
