#pragma once
#include "constants.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		enum class alpha_test : std::uint8_t
		{
			none = 0,
			greater_0 = 1,
			less_128 = 2,
			greater_equal_128 = 3,
		};

		struct pixel_options
		{
			alpha_test test;
			bool writes_color;
			bool is_gamma_space;
			bool is_double_multiply;
			bool is_gamma_blend;
			bool is_opaque;
			bool drops_fog;
			bool keeps_gamma; // 2d
		};

		enum class light_type : std::uint8_t
		{
			none,
			sun,
			sun_shadow,
			spot,
			spot_shadow,
			omni,
			omni_shadow,
		};

		struct light_pass
		{
			const MaterialPass* pass;
			light_type type;
		};

		struct pixel_recipe
		{
			const MaterialPass* base;
			std::vector<light_pass> lights; // added to the base
			bool is_dynamic;
		};

		shader_program convert_pixel_shader(const pixel_recipe& recipe, const register_map& registers, const std::set<sm3_to_dxbc::semantic>& vertex_outputs,
			const pixel_options& options, const std::string& name);
	}
}
