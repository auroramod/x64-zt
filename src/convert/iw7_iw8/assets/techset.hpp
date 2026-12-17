#pragma once

namespace zonetool::iw7::converter::iw8::techset
{
	enum generated_techset : std::uint8_t
	{
		GENERATED_TECHSET_WORLD,
		GENERATED_TECHSET_STATIC_MODEL,
		GENERATED_TECHSET_SKY,
		GENERATED_TECHSET_BRUSH_MODEL,
		GENERATED_TECHSET_COUNT,
	};

	enum generated_blend : std::uint8_t
	{
		GENERATED_BLEND_OPAQUE,
		GENERATED_BLEND_ALPHA,
		GENERATED_BLEND_ADD,
		GENERATED_BLEND_MULTIPLY,
	};

	struct generated_variant
	{
		generated_techset techset;
		generated_blend blend = GENERATED_BLEND_OPAQUE;
		bool lit = true;
		bool exposure_compensated = false;
		bool uv_anim = false;
		bool water = false;
		bool h1_ocean = false;
		bool h1_ocean_foam = false;
		bool effect = false;
		bool near_fade = false;
		bool vertex_color = false;
		bool alpha_test = false;
		bool two_sided = false;
		bool visible = true;
		bool casts_shadow = true;
	};

	struct technique_definition
	{
		zonetool::iw8::MaterialTechniqueType type;
		const char* name;
		const char* vertex_entry;
		const char* pixel_entry;
		std::vector<zonetool::iw8::MaterialRenderTargetFormat> render_target_formats;
		unsigned char color_rt_count;
		std::uint64_t custom_buffer_flags;
		unsigned char precompiled_index;
		zonetool::iw8::GfxStateBits state_bits;
		std::vector<zonetool::iw8::MaterialShaderArgument> args;
		std::vector<unsigned char> vertex_decls;
	};

	inline constexpr unsigned char h1_ocean_constant_base = 0xE7;
	inline constexpr unsigned short h1_ocean_constant_row = 9;
	inline constexpr std::array<std::uint32_t, 17> h1_ocean_constant_hashes
	{
		105790181u, 1033475292u, 1053693182u, 1069609438u, 1192193178u, 1192193179u, 1668524960u, 1668524961u, 2639530239u,
		2748500635u, 2855173199u, 3044320614u, 3346571058u, 3348684887u, 3379990750u, 3654906817u, 3754247760u,
	};

	bool uses_world_vertices(generated_techset techset);
	std::string get_techset_name(const generated_variant& variant);
	zonetool::iw8::MaterialGeometryType get_material_type(generated_techset techset);
	void dump_techset(const generated_variant& variant);
}
