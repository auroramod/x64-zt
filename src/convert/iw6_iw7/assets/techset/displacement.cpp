#include <std_include.hpp>

#include "../../include.hpp"
#include "displacement.hpp"

#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		void visit_operands(instruction_list& instructions, const std::function<void(operand_t&)>& callback)
		{
			const std::function<void(operand_t&)> visit = [&](operand_t& operand)
			{
				for (auto& index : operand.indices)
				{
					if (index.extra_operand)
					{
						index.extra_operand = std::make_shared<operand_t>(*index.extra_operand);
						visit(*index.extra_operand);
					}
				}

				callback(operand);
			};

			for (auto& instruction : instructions)
			{
				if (!is_declaration(instruction))
				{
					std::ranges::for_each(instruction.operands, visit);
				}
			}
		}

		std::uint32_t count_registers(shader_stage& stage, const std::uint32_t signature)
		{
			std::uint32_t count{};
			for (const auto& element : stage.program.get_signatures()[signature])
			{
				count = std::max(count, element.register_ + 1);
			}

			return count;
		}

		bool is_output_declaration(const instruction_t& instruction)
		{
			return is_declaration(instruction) && !instruction.operands.empty() && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_OUTPUT;
		}

		std::uint32_t get_index(const operand_t& operand, const std::uint32_t dimension)
		{
			if (operand.indices[dimension].representation != D3D10_SB_OPERAND_INDEX_IMMEDIATE32)
			{
				throw std::runtime_error("domain shader indexes its inputs");
			}

			return operand.indices[dimension].value.uint32;
		}

		instruction_list make_vertex_code(shader_stage& vertex, const std::uint32_t outputs)
		{
			auto code = vertex.instructions();
			check_single_return(code, vertex.name.data());
			code.pop_back();
			std::erase_if(code, is_output_declaration);
			visit_operands(code, [&](operand_t& operand)
			{
				if (operand.type == D3D10_SB_OPERAND_TYPE_OUTPUT)
				{
					operand = as_temp(operand, outputs + get_index(operand, 0));
				}
			});

			return code;
		}

		instruction_list make_domain_code(shader_stage& domain, const std::uint32_t outputs, const std::uint32_t corner, const std::uint32_t temps)
		{
			const auto& constants = domain.program.get_signatures()[alys::shader::chunk_pcsg];
			auto code = domain.instructions();
			check_single_return(code, domain.name.data());
			visit_operands(code, [&](operand_t& operand)
			{
				switch (operand.type)
				{
				case D3D10_SB_OPERAND_TYPE_TEMP:
					operand.indices[0].value.uint32 += temps;
					break;
				case D3D11_SB_OPERAND_TYPE_INPUT_CONTROL_POINT:
					get_index(operand, 0);
					operand = as_temp(operand, outputs + get_index(operand, 1));
					break;
				case D3D11_SB_OPERAND_TYPE_INPUT_DOMAIN_POINT:
					operand = as_temp(operand, corner);
					break;
				case D3D11_SB_OPERAND_TYPE_INPUT_PATCH_CONSTANT:
				{
					const auto element = std::ranges::find(constants, get_index(operand, 0), &signature_element::register_);
					if (element == constants.end() || element->name != "SUBDOMAIN_REMAP" || element->semantic_index > 1)
					{
						throw std::runtime_error("domain shader reads an unknown patch constant");
					}

					operand = as_temp(operand, corner + element->semantic_index);
					break;
				}
				case D3D10_SB_OPERAND_TYPE_INDEXABLE_TEMP:
				case D3D10_SB_OPERAND_TYPE_IMMEDIATE_CONSTANT_BUFFER:
					throw std::runtime_error("domain shader has a local array");
				default:
					break;
				}
			});

			return code;
		}
	}

	void flatten_displacement(shader_stage& vertex, shader_stage& domain)
	{
		const auto usage = collect_usage(domain.instructions());
		if (usage.rows.contains(MATERIAL_BUFFER) || usage.whole_buffers.contains(MATERIAL_BUFFER))
		{
			throw std::runtime_error("domain shader reads a material constant");
		}

		if (const auto vertex_usage = collect_usage(vertex.instructions()); !vertex_usage.textures.empty() || !vertex_usage.samplers.empty())
		{
			throw std::runtime_error("displaced vertex shader reads a texture");
		}

		const auto outputs = add_temps(vertex.instructions(), count_registers(vertex, alys::shader::chunk_osgn));
		const auto corner = add_temps(vertex.instructions(), 2);
		const auto temps = add_temps(vertex.instructions(), add_temps(domain.instructions(), 0));
		auto code = make_vertex_code(vertex, outputs);
		const auto domain_code = make_domain_code(domain, outputs, corner, temps);

		instruction_list declarations;
		std::ranges::copy_if(domain_code, std::back_inserter(declarations), [](const instruction_t& instruction)
		{
			return is_resource_declaration(instruction) || is_output_declaration(instruction);
		});

		insert_prologue(code, assemble([&](auto& a)
		{
			a.mov(asm_::r(corner).select("xyzw"), asm_::l(1.0f, 0.0f, 0.0f, 0.0f));
			a.mov(asm_::r(corner + 1).select("xyzw"), asm_::l(0.0f, 1.0f, 0.0f, 0.0f));
		}));
		insert_prologue(code, declarations);
		code.insert(code.end(), domain_code.begin() + first_code(domain_code), domain_code.end());

		vertex.instructions() = std::move(code);
		vertex.program.get_signatures()[alys::shader::chunk_osgn] = domain.program.get_signatures()[alys::shader::chunk_osgn];
		std::ranges::copy_if(domain.source_args, std::back_inserter(vertex.source_args), [&](const source_arg& value)
		{
			return !(value.arg.shader & vertex.flag);
		});

		remove_dead_code(vertex.instructions());
		remove_unread_inputs(vertex);
	}
}
