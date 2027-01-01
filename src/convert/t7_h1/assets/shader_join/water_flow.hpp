#pragma once

namespace zonetool::t7::converter::h1::shader_join
{
	bool reads_world_position(const std::string& vertex_program); // for the foam
	constexpr auto screen_matrix_constant = "viewProjectionMatrix"; // hold those of the H1 screen reflections
	constexpr auto screen_eye_constant = "cameraVelocity";
	constexpr auto screen_strength_constant = "debugColorOverride";

	std::string make_water_volume(const std::string& program, const std::string& vertex_program); // targets of a blended forward surface, reads the scene depth
}
