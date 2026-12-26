#pragma once
#include "pixelshader.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		enum class slot_group : std::uint8_t
		{
			depth,
			shadow,
			unlit,
			emissive,
			lit,
			light,
			thermal,
			debug,
			count,
		};

		enum class region_class : std::uint8_t
		{
			opaque = 0,
			unfogged = 1,
			fogged = 2,
			gamma = 3, // 2d
		};

		struct slot_state
		{
			alpha_test test;
			bool is_gamma_space;
			bool is_double_multiply;
		};

		struct material_variant
		{
			region_class region;
			bool is_gamma_blend;
			std::array<slot_state, static_cast<std::size_t>(slot_group::count)> groups;
		};

		struct blend_bits
		{
			std::uint32_t source;
			std::uint32_t destination;
			std::uint32_t operation;
		};

		struct state_source
		{
			std::uint32_t slot;
			std::uint32_t pass_count;
			slot_group group;
		};

		struct converted_state
		{
			std::array<std::uint32_t, 3> load_bits;
			std::array<std::uint64_t, 11> depth_stencil;
			std::uint32_t blend;
			std::uint8_t rasterizer;
		};

		std::uint8_t convert_camera_region(const Material* material);
		std::uint8_t convert_state_flags(const Material* material);
		slot_group get_slot_group(std::uint32_t slot);
		material_variant get_material_variant(const Material* material, const MaterialTechniqueSet* techset);
		std::string get_variant_suffix(const material_variant& variant);
		pixel_options get_pixel_options(const material_variant& variant, slot_group group);
		void dump_states(const Material* material, const std::string& techset, const std::string& name, const material_variant& variant,
			const std::map<std::uint32_t, state_source>& slots);
	}
}
