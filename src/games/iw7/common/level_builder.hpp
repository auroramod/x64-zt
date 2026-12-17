#pragma once

#include <string>
#include <vector>

namespace zonetool::iw7
{
	namespace level_builder
	{
		std::string strip_script_comments(const std::string& text);

		void dump_net_const_strings(const std::vector<std::string>& anims = {});
		void dump_empty_glass_world(const char* name);
		void dump_empty_fx_world(const char* name);
		void dump_script(const std::string& name, const std::string& source);
		void dump_vision(const std::string& name, const std::string& source_text, const std::string& art_script = {});

		GfxImage* generate_lightmap_second_unorm(const char* name, unsigned short width, unsigned short height,
			utils::memory::allocator& allocator);
		GfxImage* generate_ies_lookup(utils::memory::allocator& allocator);

		std::uint16_t bc6h_float_to_half(float value);
		void bc6h_encode_block(const std::uint16_t texels[16][3], std::uint8_t* out);
		unsigned int bc6h_surface_bytes(unsigned int width);
	}
}
