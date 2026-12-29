#include <std_include.hpp>

#include "../../include.hpp"
#include "effect.hpp"
#include "vertex.hpp"

#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		std::optional<std::uint32_t> find_position_temp(shader_stage& stage, const std::uint32_t screen_output)
		{
			const auto row = code_row(target::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX);
			for (const auto& instruction : stage.instructions())
			{
				if (instruction.opcode.type == D3D10_SB_OPCODE_DP4 && writes_operand(instruction, D3D10_SB_OPERAND_TYPE_OUTPUT, screen_output) && reads_constant(instruction, row))
				{
					const auto& operand = instruction.operands[instruction.operands[1].type == D3D10_SB_OPERAND_TYPE_TEMP ? 1 : 2];
					if (operand.type == D3D10_SB_OPERAND_TYPE_TEMP)
					{
						return operand.indices[0].value.uint32;
					}
				}
			}

			return {};
		}

		void add_eye_position(shader_stage& stage, const std::uint32_t output)
		{
			const auto input = find_screen_position(stage, alys::shader::chunk_isgn).register_;

			const auto temps = add_temps(stage.instructions(), 2);
			const auto local = asm_::r(temps);
			const auto world = asm_::r(temps + 1);
			insert_before_return(stage, assemble([&](auto& a)
			{
				a.mov(local.select("xyz"), asm_::v(input).select("xyzx"));
				a.mov(local.select("w"), asm_::l(1.0f));
				for (auto i = 0u; i < 3; i++)
				{
					a.dp4(world.select(alys::shader::component_x + i), local.select("xyzw"), constant_operand(code_row(target::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, i)).select("xyzw"));
				}

				a.add(asm_::o(output).select("xyz"), world.select("xyzx"), code_constant(target::CONST_SRC_CODE_WORLD_MATRIX_EYE_OFFSET).select("xyzx").neg());
			}));
		}

		bool is_fog_share(const instruction_t& instruction, const constant_row& fog, const std::map<std::uint32_t, std::uint8_t>& shares)
		{
			return std::ranges::all_of(instruction.operands, [&](const operand_t& operand)
			{
				const auto share = operand.type == D3D10_SB_OPERAND_TYPE_TEMP ? shares.find(operand.indices[0].value.uint32) : shares.end();
				return is_destination(operand) || operand.type == D3D10_SB_OPERAND_TYPE_IMMEDIATE32 || is_constant(operand, fog)
					|| (share != shares.end() && !(read_components(operand, instruction.operands[0].components.mask, instruction.opcode.type) & ~share->second));
			});
		}

		std::optional<vertex_component> find_fog_output(shader_stage& stage)
		{
			const auto row = code_row(target::CONST_SRC_CODE_FOG);
			std::map<std::uint32_t, std::uint8_t> shares;
			auto reads_fog = false;
			for (const auto& instruction : stage.instructions())
			{
				if (is_declaration(instruction) || instruction.operands.empty())
				{
					continue;
				}

				const auto reads_share = std::ranges::any_of(shares, [&](const auto& share) { return reads_temp(instruction, share.first, share.second); });
				const auto has_share = reads_share ? is_fog_share(instruction, row, shares) : reads_constant(instruction, row);
				reads_fog |= has_share;
				if (reads_share && !has_share)
				{
					break;
				}

				const auto& dest = instruction.operands[0];
				if (has_share && dest.type == D3D10_SB_OPERAND_TYPE_OUTPUT && std::popcount(dest.components.mask) == 1)
				{
					return vertex_component{dest.indices[0].value.uint32, static_cast<std::uint32_t>(std::countr_zero(dest.components.mask))};
				}

				if (dest.type == D3D10_SB_OPERAND_TYPE_TEMP)
				{
					auto& share = shares[dest.indices[0].value.uint32];
					share = static_cast<std::uint8_t>(has_share ? share | dest.components.mask : share & ~dest.components.mask);
				}
			}

			if (reads_fog)
			{
				throw std::runtime_error("vertex shader has an unknown fog output");
			}

			return {};
		}

		std::optional<vertex_component> find_copied_output(shader_stage& stage, const std::uint32_t type, const std::uint32_t index, const std::uint32_t row, const std::uint32_t component)
		{
			std::map<std::uint32_t, std::uint8_t> copies;
			const auto get_copied_mask = [&](const operand_t& source)
			{
				if (source.type == D3D10_SB_OPERAND_TYPE_TEMP)
				{
					const auto copy = copies.find(source.indices[0].value.uint32);
					return copy != copies.end() ? copy->second : std::uint8_t{};
				}

				const auto is_source = source.type == type && source.indices[0].value.uint32 == index
					&& (type != D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER || source.indices[1].value.uint32 == row);
				return static_cast<std::uint8_t>(is_source ? 1 << component : 0);
			};

			for (const auto& instruction : stage.instructions())
			{
				if (is_declaration(instruction))
				{
					continue;
				}

				std::uint8_t copied{};
				if (instruction.opcode.type == D3D10_SB_OPCODE_MOV)
				{
					const auto& source = instruction.operands[1];
					const auto source_mask = get_copied_mask(source);
					for (auto i = 0u; i < 4; i++)
					{
						const auto mask = static_cast<std::uint8_t>(1 << i);
						if ((instruction.operands[0].components.mask & mask) && (read_components(source, mask, instruction.opcode.type) & source_mask))
						{
							copied |= mask;
						}
					}
				}

				for (const auto& dest : instruction.operands)
				{
					if (!is_destination(dest))
					{
						continue;
					}

					if (dest.type == D3D10_SB_OPERAND_TYPE_OUTPUT && copied)
					{
						return vertex_component{dest.indices[0].value.uint32, static_cast<std::uint32_t>(std::countr_zero(copied))};
					}

					if (dest.type == D3D10_SB_OPERAND_TYPE_TEMP)
					{
						auto& copy = copies[dest.indices[0].value.uint32];
						copy = static_cast<std::uint8_t>((copy & ~dest.components.mask) | copied);
					}
				}
			}

			return {};
		}

		void convert_binormal_sign(shader_stage& stage)
		{
			const auto position = find_register(stage, alys::shader::chunk_isgn, "SV_POSITION", 0);
			const auto tangent = find_register(stage, alys::shader::chunk_isgn, "TEXCOORD", 2);
			auto& instructions = stage.instructions();
			std::vector<operand_t*> operands;
			for (auto& instruction : instructions)
			{
				if (instruction.opcode.type != D3D10_SB_OPCODE_LT)
				{
					continue;
				}

				for (auto& operand : instruction.operands)
				{
					if (position && operand.type == D3D10_SB_OPERAND_TYPE_INPUT && operand.indices[0].value.uint32 == *position)
					{
						operands.emplace_back(&operand);
					}
				}
			}

			if (operands.empty())
			{
				return;
			}

			if (!tangent)
			{
				throw std::runtime_error("binormal sign has no tangent");
			}

			for (auto& instruction : instructions)
			{
				if (is_input_declaration(instruction) && instruction.operands[0].indices[0].value.uint32 == *tangent)
				{
					instruction.operands[0].components.mask = 0xF;
				}
			}

			find_signature_element(stage.program, alys::shader::chunk_isgn, [&](const signature_element& entry)
			{
				return entry.register_ == *tangent;
			}, "tangent").rw_mask = 0xF;

			const auto temp = add_temps(instructions, 1);
			for (auto* operand : operands)
			{
				*operand = as_temp(*operand, temp);
			}

			stage.add_prologue([&](auto& a)
			{
				const auto sign = asm_::r(temp).select("w");
				a.lt(sign, asm_::l(0.0f), asm_::v(*tangent).select("w"));
				a.movc(sign, sign, asm_::l(-1.0f), asm_::l(1.0f));
			});
		}

		std::vector<vertex_component> find_scaled_outputs(const instruction_list& instructions, const std::uint32_t temp, const std::uint8_t component)
		{
			std::vector<vertex_component> result;
			std::map<std::uint32_t, std::uint8_t> scaled{{temp, component}};
			for (const auto& instruction : instructions)
			{
				if (is_declaration(instruction) || instruction.operands.empty() || !is_destination(instruction.operands[0]))
				{
					continue;
				}

				const auto& dest = instruction.operands[0];
				std::uint8_t mask{};
				for (auto i = 0u; i < 4; i++)
				{
					const auto written = static_cast<std::uint8_t>(dest.components.mask & (1u << i));
					const auto reads_scaled = [&](const operand_t& operand)
					{
						return written && operand.type == D3D10_SB_OPERAND_TYPE_TEMP && !is_destination(operand)
							&& (read_components(operand, written, instruction.opcode.type) & scaled[operand.indices[0].value.uint32]);
					};

					const auto count = std::ranges::count_if(instruction.operands, reads_scaled);
					if (!count)
					{
						continue;
					}

					const auto type = instruction.opcode.type;
					const auto keeps_scale = type == D3D10_SB_OPCODE_MOV || type == D3D10_SB_OPCODE_MUL || (type == D3D10_SB_OPCODE_DIV && reads_scaled(instruction.operands[1]));
					if (count != 1 || !keeps_scale)
					{
						throw std::runtime_error("vertex shader has an unknown ambient output");
					}

					mask |= written;
					if (dest.type == D3D10_SB_OPERAND_TYPE_OUTPUT)
					{
						result.emplace_back(dest.indices[0].value.uint32, i);
					}
				}

				if (dest.type == D3D10_SB_OPERAND_TYPE_TEMP)
				{
					auto& target = scaled[dest.indices[0].value.uint32];
					target = static_cast<std::uint8_t>((target & ~dest.components.mask) | mask);
				}
			}

			return result;
		}

		std::optional<ambient_light> convert_ambient(shader_stage& stage)
		{
			auto& instructions = stage.instructions();
			const auto row = find_code_row(stage, CONST_SRC_CODE_LIGHT_PROBE_AMBIENT);
			const auto reads_ambient = row && std::ranges::any_of(instructions, [&](const instruction_t& instruction)
			{
				return !is_declaration(instruction) && reads_constant(instruction, *row);
			});

			if (!reads_ambient)
			{
				return {};
			}

			const auto temps = add_temps(instructions, 3);
			redirect_constant(instructions, *row, temps);
			if (const auto sun = find_code_row(stage, CONST_SRC_CODE_LIGHT_POSITION))
			{
				redirect_constant(instructions, *sun, temps + 2);
				stage.add_prologue([&](auto& a)
				{
					a.mov(asm_::r(temps + 2).select("xyzw"), code_constant(target::CONST_SRC_CODE_SUN_LIGHT_DIR).select("xyzw"));
				});
			}

			stage.declare([&](auto& a)
			{
				a.dcl_resource_raw(asm_::t(IW7_SLOT_MODEL_PROBES));
			});

			stage.add_prologue([&](auto& a)
			{
				const auto ambient = asm_::r(temps);
				const auto address = asm_::r(temps + 1);
				a.ftoi(address.select("x"), code_constant(target::CONST_SRC_CODE_SH_PROBE_PARAMS).select("y"));
				a.ishl(address.select("x"), address.select("x"), uint_literal(6));
				a.iadd(address.select("xyzw"), address.select("xxxx"), uint_literals(0, 16, 36, 52)); // coefficients 0, 9, 18 and 27
				for (auto i = 0u; i < 4; i++)
				{
					const auto component = alys::shader::component_x + i;
					a.ld_raw(ambient.select(component), address.select(component), asm_::t(IW7_SLOT_MODEL_PROBES).select("x"));
				}

				a.ushr(ambient.select("yw"), ambient.select("yyyw"), uint_literal(16));
				a.f16tof32(ambient.select("xyzw"), ambient.select("xyzw"));
				a.mul(ambient.select("xyz"), ambient.select("xyzx"), asm_::l(0.2820948f, 0.2820948f, 0.2820948f, 0.0f));
				a.mov(address.select("w"), ambient.select("w"));
				a.mov(ambient.select("w"), asm_::l(1.0f));
			});

			return ambient_light{temps + 1, find_scaled_outputs(instructions, temps, 0x8)};
		}

		void convert_instances(shader_stage& stage)
		{
			auto& instructions = stage.instructions();
			auto input = 0u;
			for (const auto& element : stage.program.get_signatures()[alys::shader::chunk_isgn])
			{
				input = std::max(input, element.register_ + 1);
			}

			const auto params_row = code_row(target::CONST_SRC_CODE_SH_PROBE_PARAMS);
			const auto reads_probe = std::ranges::any_of(std::array{&instructions, &stage.prologue}, [&](const instruction_list* code)
			{
				return std::ranges::any_of(*code, [&](const instruction_t& instruction)
				{
					return !is_declaration(instruction) && reads_constant(instruction, params_row);
				});
			});

			const auto world = add_temps(instructions, 6);
			const auto params = world + 4;
			const auto address = asm_::r(world + 5);
			for (auto* code : {&instructions, &stage.prologue})
			{
				for (auto i = 0u; i < 4; i++)
				{
					redirect_constant(*code, code_row(target::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, i), world + i);
				}

				redirect_constant(*code, params_row, params);
			}

			auto prologue = assemble([&](auto& a)
			{
				const auto instances = asm_::create_operand<D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER>(INSTANCE_BUFFER);
				a.ishl(address.select("x"), asm_::v(input).select("x"), uint_literal(2));
				for (auto i = 0u; i < 3; i++)
				{
					a.mov(asm_::r(world + i).select("xyzw"), instances[address.select("x") + i].select("xyzw"));
				}

				a.mov(asm_::r(world + 3).select("xyzw"), asm_::l(0.0f, 0.0f, 0.0f, 1.0f));
				if (reads_probe)
				{
					const auto lighting = asm_::create_operand<D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER>(INSTANCE_LIGHTING_BUFFER);
					a.mov(address.select("x"), asm_::v(input).select("x"));
					a.mov(asm_::r(params).select("xyzw"), lighting[address.select("x") + 0u].select("xyzw"));
				}
			});

			stage.prologue.insert(stage.prologue.begin(), prologue.begin(), prologue.end());
			stage.program.add_input("SV_InstanceID", 0, "x", input, alys::shader::INSTID, alys::shader::format_uint, "x");
			stage.declare([&](auto& a)
			{
				a.dcl_input_sgv(asm_::v(input).select("x"), asm_::instance_id);
				a.dcl_constantbuffer(asm_::cb(INSTANCE_BUFFER, 512), asm_::dynamic_indexed);
				if (reads_probe)
				{
					a.dcl_constantbuffer(asm_::cb(INSTANCE_LIGHTING_BUFFER, 128), asm_::dynamic_indexed);
				}
			});
		}

		void make_precise(instruction_list& instructions)
		{
			for (auto& instruction : instructions)
			{
				if (!is_declaration(instruction) && !instruction.operands.empty() && instruction.operands[0].type == D3D10_SB_OPERAND_TYPE_TEMP)
				{
					instruction.opcode.controls |= static_cast<std::uint32_t>(instruction.operands[0].components.mask) << 8;
				}
			}
		}

		vertex_outputs add_position_output(shader_stage& stage, const char* components)
		{
			vertex_outputs outputs{};
			std::uint32_t screen_output{};
			for (const auto& element : stage.program.get_signatures()[alys::shader::chunk_osgn])
			{
				outputs.position = std::max(outputs.position, element.register_ + 1);
				if (element.name == "TEXCOORD")
				{
					outputs.position_index = std::max(outputs.position_index, element.semantic_index + 1);
				}
				else if (element.name == "SV_POSITION" || element.name == "SV_Position")
				{
					screen_output = element.register_;
				}
			}

			const auto position = find_position_temp(stage, screen_output);
			stage.program.add_output("TEXCOORD", outputs.position_index, components, outputs.position, alys::shader::NONE, alys::shader::format_float, "");
			stage.declare([&](auto& a)
			{
				a.dcl_output(asm_::o(outputs.position).select(components));
			});

			if (!position)
			{
				add_eye_position(stage, outputs.position);
				return outputs;
			}

			auto& instructions = stage.instructions();
			const auto row = code_row(target::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX);
			const auto entry = std::ranges::find_if(instructions, [&](const instruction_t& instruction)
			{
				return !is_declaration(instruction) && reads_constant(instruction, row);
			});

			const auto index = static_cast<std::size_t>(entry - instructions.begin());
			replace_range(instructions, index, index, assemble([&](auto& a)
			{
				a.mov(asm_::o(outputs.position).select("xyz"), asm_::r(*position).select("xyzx"));
			}));

			return outputs;
		}
	}

	std::optional<vertex_outputs> convert_vertex(shader_stage& stage, const vertex_options& options)
	{
		const auto ambient = convert_ambient(stage);
		bind_constants(stage);
		bind_resources(stage);

		std::optional<vertex_outputs> outputs;
		if (options.shaded)
		{
			const auto fog = find_fog_output(stage);
			const auto params = code_row(target::CONST_SRC_CODE_SH_PROBE_PARAMS);
			const auto baked = find_register(stage, alys::shader::chunk_isgn, "TEXCOORD", IW6_VERTEX_LIGHTING_INPUT);
			outputs = add_position_output(stage, ambient ? "xyzw" : "xyz");
			outputs->fog = fog;
			outputs->probe = find_copied_output(stage, D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER, params.buffer, params.row, 1);
			if (baked && options.model)
			{
				outputs->sun_visibility = find_copied_output(stage, D3D10_SB_OPERAND_TYPE_INPUT, *baked, 0, 0);
			}

			if (ambient)
			{
				outputs->sun_shares = ambient->sun_shares;
				insert_before_return(stage, assemble([&](auto& a)
				{
					a.mov(asm_::o(outputs->position).select("w"), asm_::r(ambient->visibility).select("w"));
				}));
			}
		}

		if (options.model)
		{
			convert_binormal_sign(stage);
		}

		if (options.instanced)
		{
			convert_instances(stage);
		}

		if (options.source == vertex_source::effect_quads)
		{
			convert_quad_inputs(stage);
		}
		else if (options.source == vertex_source::effect_mesh)
		{
			convert_frame_blend(stage);
		}

		finish_stage(stage);
		make_precise(stage.instructions());
		return outputs;
	}

	namespace
	{
		bool reads_stream(shader_stage& stage, const std::uint8_t dest)
		{
			if (dest >= IW6_STREAM_DST_TEXCOORD_0)
			{
				return find_register(stage, alys::shader::chunk_isgn, "TEXCOORD", dest - IW6_STREAM_DST_TEXCOORD_0).has_value();
			}

			return dest != target::STREAM_DST_NORMAL || find_register(stage, alys::shader::chunk_isgn, "NORMAL", 0);
		}
	}

	target::MaterialVertexDeclaration* convert_vertex_decl(const MaterialVertexDeclaration* source, utils::memory::allocator& allocator, shader_stage* reader)
	{
		auto* decl = allocator.allocate<target::MaterialVertexDeclaration>();
		auto sources = 0u;
		for (const auto& stream : std::span(source->routing.data, source->streamCount))
		{
			const auto is_texcoord = stream.dest >= IW6_STREAM_DST_TEXCOORD_0;
			if (reader && !reads_stream(*reader, stream.dest))
			{
				continue;
			}

			auto& routing = decl->routing.data[decl->streamCount++];
			routing.source = stream.source;
			routing.dest = static_cast<std::uint8_t>(is_texcoord ? stream.dest - IW6_STREAM_DST_TEXCOORD_0 + target::STREAM_DST_TEXCOORD_0 : stream.dest);
			routing.mask = stream.mask;
			decl->hasOptionalSource |= stream.source > target::STREAM_SRC_TANGENT;
			sources |= 1u << stream.source;
		}

		decl->name = reader ? allocator.duplicate_string(std::format("{}_{:x}", source->name, sources)) : source->name;
		return decl;
	}
}
