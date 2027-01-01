#include <std_include.hpp>

#include "../../include.hpp"
#include "../vertexshader.hpp"
#include "ambient_sun.hpp"
#include "light_setup.hpp"
#include "shader_args.hpp"
#include "shader_program.hpp"

#include <formats/shaders/dxbc_analysis.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		std::span<MaterialShaderArgument> get_args(const MaterialPass& pass)
		{
			return {pass.args, pass.args ? static_cast<std::size_t>(pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount) : 0u};
		}

		std::span<MaterialPass> get_passes(MaterialTechnique* technique)
		{
			return {technique->passArray, technique->hdr.passCount};
		}

		MaterialShaderArgument* find_code_const(const MaterialPass& pass, const std::uint32_t index)
		{
			const auto args = get_args(pass);
			const auto arg = std::ranges::find_if(args, [&](const MaterialShaderArgument& arg)
			{
				return arg.type == MTL_ARG_CODE_CONST && arg.u.codeConst.index == index;
			});

			return arg == args.end() ? nullptr : &*arg;
		}

		bool uses_ambient_probe(const MaterialTechniqueSet* asset)
		{
			return std::ranges::any_of(asset->techniques, [](MaterialTechnique* technique)
			{
				return technique && std::ranges::any_of(get_passes(technique), [](const MaterialPass& pass)
				{
					return find_code_const(pass, CONST_SRC_CODE_LIGHT_PROBE_AMBIENT) != nullptr;
				});
			});
		}

		MaterialVertexShader* scale_ambient_sun(const MaterialVertexShader* asset, const dxbc::constant_row& ambient, const dxbc::constant_row& sun,
			utils::memory::allocator& allocator)
		{
			auto shader = alys::shader::shader_object::parse(get_program(asset));
			auto& instructions = shader.get_instructions();
			const auto temp = dxbc::add_temps(instructions, 1);
			const auto is_ambient = [&](const dxbc::operand_t& operand)
			{
				return operand.type == D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER && operand.indices[0].value.uint32 == ambient.buffer
					&& operand.indices[1].value.uint32 == ambient.row;
			};

			auto is_scaled = false;
			dxbc::rewrite(instructions, [&](alys::shader::assembler& a, const dxbc::instruction_t& instruction)
			{
				const auto source = std::ranges::find_if(instruction.operands, is_ambient);
				if (source == instruction.operands.end())
				{
					return false;
				}

				auto value = *source;
				value.extensions.clear();
				a.mov(asm_::r(temp).select("xyz").mask(), alys::shader::operand_proxy(value).select("xyzz").swz());
				a.max(asm_::r(temp).select("w").mask(), dxbc::constant_operand(sun).select("zzzz").swz(), asm_::l(0.0f, 0.0f, 0.0f, 0.0f));
				a.mul(asm_::r(temp).select("w").mask(), asm_::r(temp).select("wwww").swz(), alys::shader::operand_proxy(value).select("wwww").swz());

				auto scaled = instruction;
				for (auto& operand : scaled.operands)
				{
					if (is_ambient(operand))
					{
						operand = dxbc::as_temp(operand, temp);
					}
				}

				a(scaled);
				is_scaled = true;
				return true;
			});

			if (!is_scaled)
			{
				return nullptr;
			}

			for (auto& instruction : instructions)
			{
				if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER && instruction.operands[0].indices[0].value.uint32 == sun.buffer)
				{
					auto& size = instruction.operands[0].indices[1].value.uint32;
					size = std::max(size, sun.row + 1);
				}
			}

			auto* new_asset = create_shader<MaterialVertexShader>(shader.serialize(), allocator);
			new_asset->name = allocator.duplicate_string(std::format("{}_{}", asset->name, new_asset->name));

			return new_asset;
		}

		std::size_t find_or_add_object_const(MaterialPass& pass, std::vector<MaterialShaderArgument>& args, const std::uint32_t index)
		{
			if (const auto* arg = find_code_const(pass, index))
			{
				return arg - pass.args;
			}

			MaterialShaderArgument new_arg{};
			new_arg.type = MTL_ARG_CODE_CONST;
			new_arg.u.codeConst.index = static_cast<std::uint16_t>(index);
			new_arg.u.codeConst.rowCount = 1;

			const auto object_end = static_cast<std::size_t>(pass.perPrimArgCount + pass.perObjArgCount);
			for (auto i = static_cast<std::size_t>(pass.perPrimArgCount); i < object_end; i++)
			{
				if (args[i].type == MTL_ARG_CODE_CONST)
				{
					new_arg.dest = std::max(new_arg.dest, static_cast<unsigned short>(args[i].dest + args[i].u.codeConst.rowCount));
				}
			}

			args.insert(args.begin() + object_end, new_arg);
			pass.perObjArgCount++;
			return object_end;
		}

		bool scale_ambient_sun(MaterialPass& pass, const std::uint32_t tech_type, utils::memory::allocator& allocator)
		{
			if (!pass.args || !pass.vertexShader || !pass.vertexShader->prog.loadDef.program)
			{
				return false;
			}

			auto new_pass = pass;
			const auto args = get_args(pass);
			std::vector new_args(args.begin(), args.end());
			auto& sun = new_args[find_or_add_object_const(new_pass, new_args, is_db_tech(tech_type) ? CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_0 : CONST_SRC_CODE_LIGHT_POSITION)];
			sun.shader |= shader_flag_vertex_shader;

			const auto* probe = find_code_const(pass, CONST_SRC_CODE_LIGHT_PROBE_AMBIENT);
			const auto ambient = probe ? dxbc::constant_row{cb_index_t::primitive, probe->dest} : dxbc::constant_row{7, 0}; // instance lighting
			new_pass.vertexShader = scale_ambient_sun(pass.vertexShader, ambient, {cb_index_t::object, sun.dest}, allocator);
			if (!new_pass.vertexShader)
			{
				return false;
			}

			new_pass.args = allocator.allocate_array<MaterialShaderArgument>(new_args.size());
			std::ranges::copy(new_args, new_pass.args);
			pass = new_pass;
			vertexshader::dump(pass.vertexShader);
			return true;
		}

		MaterialTechnique* scale_ambient_sun(MaterialTechnique* asset, const std::uint32_t tech_type, utils::memory::allocator& allocator)
		{
			const auto size = sizeof(MaterialTechniqueHeader) + sizeof(MaterialPass) * asset->hdr.passCount;
			auto* new_asset = allocator.manual_allocate<MaterialTechnique>(size);
			std::memcpy(new_asset, asset, size);

			auto is_scaled = false;
			for (auto& pass : get_passes(new_asset))
			{
				is_scaled |= scale_ambient_sun(pass, tech_type, allocator);
			}

			return is_scaled ? new_asset : asset;
		}
	}

	MaterialTechniqueSet* scale_ambient_sun(MaterialTechniqueSet* asset, utils::memory::allocator& allocator) // h1 0x6D658D has no sun height
	{
		if (!uses_ambient_probe(asset))
		{
			return asset;
		}

		auto* new_asset = allocator.allocate<MaterialTechniqueSet>();
		*new_asset = *asset;

		std::unordered_map<MaterialTechnique*, MaterialTechnique*> techniques;
		for (auto i = 0u; i < TECHNIQUE_COUNT; i++)
		{
			auto* technique = asset->techniques[i];
			if (!technique || !is_sun_tech(i))
			{
				continue;
			}

			auto& new_technique = techniques[technique];
			if (!new_technique)
			{
				new_technique = scale_ambient_sun(technique, i, allocator);
			}

			new_asset->techniques[i] = new_technique;
		}

		return new_asset;
	}
}
