#include <std_include.hpp>

#include "../../include.hpp"
#include "code_sources.hpp"
#include "stage.hpp"

#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		void bind_custom_samplers(const std::uint8_t flags, std::map<std::uint32_t, std::uint32_t>& textures, std::map<std::uint32_t, std::uint32_t>& samplers)
		{
			if (flags & CUSTOM_SAMPLER_REFLECTION_PROBE)
			{
				textures.emplace(1, code_slot(target::TEXTURE_SRC_CODE_REFLECTION_PROBE));
				samplers.emplace(1, code_sampler(target::TEXTURE_SRC_CODE_REFLECTION_PROBE));
			}

			if (flags & CUSTOM_SAMPLER_LIGHTMAP_PRIMARY)
			{
				textures.emplace(2, IW7_SLOT_LIGHTMAP_PRIMARY);
				samplers.emplace(2, code_sampler(target::TEXTURE_SRC_CODE_LINEAR_CLAMP));
			}

			if (flags & CUSTOM_SAMPLER_LIGHTMAP_SECONDARY)
			{
				textures.emplace(3, IW7_SLOT_LIGHTMAP_SECONDARY);
				samplers.emplace(3, code_sampler(target::TEXTURE_SRC_CODE_LINEAR_CLAMP));
			}
		}
	}

	std::uint32_t code_slot(const std::uint32_t source)
	{
		return CODE_SLOT_BASE + source;
	}

	std::uint32_t code_sampler(const std::uint32_t source)
	{
		return CODE_SAMPLER_BASE + source;
	}

	constant_row code_row(const std::uint32_t source, const std::uint32_t row)
	{
		return {STABLE_BUFFER, CODE_ROW_BASE + source * 4 + row};
	}

	alys::shader::operand_proxy code_constant(const std::uint32_t source)
	{
		return constant_operand(code_row(source));
	}

	std::optional<constant_row> find_code_row(const shader_stage& stage, const std::uint32_t source)
	{
		const auto entry = std::ranges::find_if(stage.source_args, [&](const source_arg& value)
		{
			return value.arg.type == MTL_ARG_CODE_CONST && value.arg.u.codeConst.index == source;
		});

		return entry != stage.source_args.end() ? std::optional<constant_row>({entry->buffer, entry->arg.dest}) : std::nullopt;
	}

	std::optional<std::uint32_t> find_register(shader_stage& stage, const std::uint32_t signature, const std::string& name, const std::uint32_t index)
	{
		for (const auto& element : stage.program.get_signatures()[signature])
		{
			if (element.name == name && element.semantic_index == index)
			{
				return element.register_;
			}
		}

		return {};
	}

	const signature_element& find_screen_position(shader_stage& stage, const std::uint32_t signature)
	{
		return find_signature_element(stage.program, signature, [](const signature_element& entry)
		{
			return utils::string::to_lower(entry.name) == "sv_position";
		}, "SV_POSITION");
	}

	void insert_before_return(shader_stage& stage, const instruction_list& code)
	{
		auto& instructions = stage.instructions();
		dxbc::check_single_return(instructions, stage.name.data());
		const auto end = std::ranges::find_if(instructions, [](const instruction_t& instruction)
		{
			return instruction.opcode.type == D3D10_SB_OPCODE_RET;
		});

		instructions.insert(end, code.begin(), code.end());
	}

	std::uint32_t copy_input(shader_stage& stage, const std::uint32_t input)
	{
		auto& instructions = stage.instructions();
		const auto declares_input = [&](const instruction_t& instruction)
		{
			return (is_input_declaration(instruction) || is_input_ps_declaration(instruction)) && instruction.operands[0].indices[0].value.uint32 == input;
		};

		instruction_list input_declarations;
		std::ranges::copy_if(instructions, std::back_inserter(input_declarations), declares_input);
		std::erase_if(instructions, declares_input);

		const auto copy = add_temps(instructions, 1);
		replace_input(instructions, input, copy);
		stage.declarations.insert(stage.declarations.end(), input_declarations.begin(), input_declarations.end());
		stage.add_prologue([&](auto& a)
		{
			for (const auto& declaration : input_declarations)
			{
				operand_t dest = asm_::r(copy).select("xyzw").mask();
				dest.components.mask = declaration.operands[0].components.mask;
				a.mov(dest, asm_::v(input).select("xyzw").swz());
			}
		});

		return copy;
	}

	void bind_constants(shader_stage& stage)
	{
		auto& instructions = stage.instructions();
		for (const auto& [buffer, arg] : stage.source_args)
		{
			if (arg.type == MTL_ARG_LITERAL_CONST)
			{
				literal_row values{};
				std::memcpy(values.data(), arg.u.literalConst, sizeof(values));
				replace_constant(instructions, {buffer, arg.dest}, values);
			}
			else if (arg.type == MTL_ARG_CODE_CONST)
			{
				if (const auto fixed = get_fixed_constant(arg.u.codeConst.index))
				{
					replace_constant(instructions, {buffer, arg.dest}, *fixed);
					continue;
				}

				const auto source = get_code_constant(arg.u.codeConst.index);
				for (auto i = 0u; source && i < arg.u.codeConst.rowCount; i++)
				{
					replace_constant(instructions, {buffer, arg.dest + i}, code_row(*source, arg.u.codeConst.firstRow + i));
				}
			}
		}
	}

	void bind_resources(shader_stage& stage)
	{
		std::map<std::uint32_t, std::uint32_t> textures;
		std::map<std::uint32_t, std::uint32_t> samplers;
		bind_custom_samplers(stage.custom_samplers, textures, samplers);

		auto& instructions = stage.instructions();
		const auto usage = collect_usage(instructions);
		for (const auto& [buffer, arg] : stage.source_args)
		{
			switch (arg.type)
			{
			case MTL_ARG_MATERIAL_TEXTURE:
				textures.emplace(arg.dest, LOCAL_SLOT_BASE + arg.dest);
				break;
			case MTL_ARG_MATERIAL_SAMPLER:
				samplers.emplace(arg.dest, MATERIAL_SAMPLER_BASE + arg.dest);
				break;
			case MTL_ARG_CODE_TEXTURE:
				if (usage.textures.contains(arg.dest))
				{
					textures.emplace(arg.dest, code_slot(get_code_texture(arg.u.codeSampler)));
				}
				break;
			case MTL_ARG_CODE_SAMPLER:
				if (usage.samplers.contains(arg.dest))
				{
					samplers.emplace(arg.dest, code_sampler(get_code_texture(arg.u.codeSampler)));
				}
				break;
			default:
				break;
			}
		}

		relocate_slots(instructions, D3D10_SB_OPERAND_TYPE_RESOURCE, textures);
		relocate_slots(instructions, D3D10_SB_OPERAND_TYPE_SAMPLER, samplers);
	}

	void remove_unread_inputs(shader_stage& stage)
	{
		std::set<std::uint32_t> inputs;
		auto& instructions = stage.instructions();
		for (const auto& instruction : instructions)
		{
			for (const auto& operand : instruction.operands)
			{
				if (!is_declaration(instruction) && operand.type == D3D10_SB_OPERAND_TYPE_INPUT)
				{
					inputs.emplace(operand.indices[0].value.uint32);
				}
			}
		}

		std::erase_if(instructions, [&](const instruction_t& instruction)
		{
			return (is_input_declaration(instruction) || is_input_ps_declaration(instruction)) && !inputs.contains(instruction.operands[0].indices[0].value.uint32);
		});

		std::erase_if(stage.program.get_signatures()[alys::shader::chunk_isgn], [&](const signature_element& element)
		{
			return !inputs.contains(element.register_);
		});
	}

	void remove_unread_outputs(shader_stage& vertex, shader_stage* pixel)
	{
		std::set<std::uint32_t> outputs{find_screen_position(vertex, alys::shader::chunk_osgn).register_};
		if (pixel)
		{
			for (const auto& element : pixel->program.get_signatures()[alys::shader::chunk_isgn])
			{
				outputs.emplace(element.register_);
			}
		}

		std::erase_if(vertex.instructions(), [&](const instruction_t& instruction)
		{
			return !instruction.operands.empty() && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_OUTPUT && !outputs.contains(instruction.operands[0].indices[0].value.uint32);
		});

		std::erase_if(vertex.program.get_signatures()[alys::shader::chunk_osgn], [&](const signature_element& element)
		{
			return !outputs.contains(element.register_);
		});

		remove_dead_code(vertex.instructions());
		remove_unread_inputs(vertex);
	}

	void finish_stage(shader_stage& stage)
	{
		auto& instructions = stage.instructions();
		insert_prologue(instructions, stage.prologue);
		insert_prologue(instructions, stage.declarations);
		stage.prologue.clear();
		stage.declarations.clear();
		check_operands(instructions, stage.name);
		remove_dead_code(instructions);
		remove_unused_declarations(instructions);
		compact_temps(instructions);

		std::set<std::uint32_t> declared;
		std::erase_if(instructions, [&](const instruction_t& instruction)
		{
			return instruction.opcode.type == D3D10_SB_OPCODE_DCL_SAMPLER && !declared.emplace(instruction.operands[0].indices[0].value.uint32).second;
		});

		for (const auto sampler : collect_usage(instructions).samplers)
		{
			if (!declared.contains(sampler))
			{
				insert_prologue(instructions, assemble([&](auto& a)
				{
					a.dcl_sampler(asm_::s(sampler), asm_::mode_default);
				}));
			}
		}
	}
}
