#pragma once

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace target = zonetool::iw7;

	using namespace dxbc;

	enum constant_buffer : std::uint32_t
	{
		PER_PRIM_BUFFER,
		PER_OBJECT_BUFFER,
		STABLE_BUFFER,
		MATERIAL_BUFFER,
		INSTANCE_BUFFER = 5,
		INSTANCE_LIGHTING_BUFFER = 8,
	};

	enum stage_slot : std::uint32_t
	{
		CODE_ROW_BASE = 4096, // rows of the stable buffer before the pass is packed
		LOCAL_SLOT_BASE = 1000, // material textures before the slots are packed, plus the IW6 slot
		CODE_SLOT_BASE = 2000, // plus the IW7 code texture
		MATERIAL_SAMPLER_BASE = 100, // plus the IW6 sampler
		CODE_SAMPLER_BASE = 200, // plus the IW7 code sampler
	};

	enum custom_sampler_flags : std::uint8_t
	{
		CUSTOM_SAMPLER_REFLECTION_PROBE = 0x1,
		CUSTOM_SAMPLER_LIGHTMAP_PRIMARY = 0x2,
		CUSTOM_SAMPLER_LIGHTMAP_SECONDARY = 0x4,
	};

	enum iw7_texture_slot : std::uint32_t
	{
		IW7_SLOT_LIGHTMAP_PRIMARY = 2,
		IW7_SLOT_LIGHTMAP_SECONDARY = 3,
		IW7_SLOT_LIGHTMAP_SECONDARY_UNORM = 4,
		IW7_SLOT_MODEL_PROBES = 20,
		IW7_SLOT_LIGHTS = 24,
		IW7_SLOT_SPOT_SHADOWS = 25,
		IW7_SLOT_REFLECTION_PROBES = 31,
		IW7_SLOT_REFLECTION_PROBE_MASKS = 32,
		IW7_SLOT_REFLECTION_PROBE_LUMA = 33,
		IW7_SLOT_EFFECT_QUADS = 34,
		IW7_SLOT_LIGHT_TILES = 35,
		IW7_SLOT_LIGHT_Z_BINS = 37,
	};

	struct source_arg
	{
		std::uint32_t buffer;
		MaterialShaderArgument arg;
	};

	struct shader_stage
	{
		target::MaterialShaderStageFlags flag;
		std::string name;
		std::uint8_t custom_samplers;
		alys::shader::shader_object program;
		std::vector<source_arg> source_args;
		instruction_list prologue;
		instruction_list declarations;

		instruction_list& instructions()
		{
			return this->program.get_instructions();
		}

		template <typename Callback>
		void add_prologue(Callback&& emit)
		{
			std::ranges::move(assemble(emit), std::back_inserter(this->prologue));
		}

		template <typename Callback>
		void declare(Callback&& emit)
		{
			std::ranges::move(assemble(emit), std::back_inserter(this->declarations));
		}
	};

	std::uint32_t code_slot(std::uint32_t source);
	std::uint32_t code_sampler(std::uint32_t source);
	constant_row code_row(std::uint32_t source, std::uint32_t row = 0);
	alys::shader::operand_proxy code_constant(std::uint32_t source);
	std::optional<constant_row> find_code_row(const shader_stage& stage, std::uint32_t source);
	std::optional<std::uint32_t> find_register(shader_stage& stage, std::uint32_t signature, const std::string& name, std::uint32_t index);
	const signature_element& find_screen_position(shader_stage& stage, std::uint32_t signature);
	void insert_before_return(shader_stage& stage, const instruction_list& code);
	std::uint32_t copy_input(shader_stage& stage, std::uint32_t input);
	void bind_constants(shader_stage& stage);
	void bind_resources(shader_stage& stage);
	void remove_unread_inputs(shader_stage& stage);
	void remove_unread_outputs(shader_stage& vertex, shader_stage* pixel);
	void finish_stage(shader_stage& stage);
}
