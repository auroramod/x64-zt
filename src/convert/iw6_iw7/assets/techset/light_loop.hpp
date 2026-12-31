#pragma once

#include "pixel.hpp"

namespace zonetool::iw6::converter::iw7::techset::native
{
	enum light_record_offset : std::uint32_t // sub_140E5FC90 of iw7
	{
		LIGHT_RECORD_COLOR = 0,
		LIGHT_RECORD_DIRECTION = 16,
		LIGHT_RECORD_FLAGS = 28,
		LIGHT_RECORD_BULB_RADIUS = 44,
		LIGHT_RECORD_ORIGIN = 48, // w: 1 / radius
		LIGHT_RECORD_CONE = 64, // scale, offset
		LIGHT_RECORD_FALLOFF = 76,
	};

	enum light_record_flags : std::uint32_t // sub_140E5FC90 of iw7
	{
		LIGHT_RECORD_TYPE_SPOT = 2, // bits 8 and 9
		LIGHT_RECORD_DYNAMIC = 0x20000000,
	};

	struct light_loop_temps
	{
		std::uint32_t range;
		std::uint32_t word;
		std::uint32_t record;
		std::uint32_t factor;
		std::uint32_t value;
		std::uint32_t color;
		std::uint32_t direction;
		std::uint32_t row;
		std::uint32_t term;
	};

	struct code_unit
	{
		std::size_t begin;
		std::size_t end;
		std::map<std::uint32_t, std::uint8_t> reads;
		std::map<std::uint32_t, std::uint8_t> writes;
	};

	struct light_setup // code that reads nothing but the light color
	{
		std::size_t end;
		std::map<std::uint32_t, std::uint8_t> colors; // that the other code reads
	};

	struct gamma_tail
	{
		std::uint32_t color;
		instruction_list code;
	};

	void set_specular_scale(float scale); // r_specularColorScale of the map
	alys::shader::operand_proxy::with_components get_specular_scale();
	void add_light_loop(shader_stage& stage, const pixel_temps& temps, std::uint32_t position_input, std::uint32_t screen_input);
}
