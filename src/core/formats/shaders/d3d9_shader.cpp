#include <std_include.hpp>

#include "d3d9_shader.hpp"

namespace d3d9_shader
{
	namespace
	{
		class token_reader
		{
		public:
			explicit token_reader(const std::span<const std::uint32_t> tokens)
				: tokens_(tokens)
			{
			}

			std::uint32_t next()
			{
				if (this->position_ >= this->tokens_.size())
				{
					throw std::runtime_error("d3d9 shader is truncated");
				}

				return this->tokens_[this->position_++];
			}

			void skip(const std::size_t count)
			{
				this->position_ += count;
			}

		private:
			std::span<const std::uint32_t> tokens_;
			std::size_t position_{};
		};

		register_id parse_register(const std::uint32_t token)
		{
			const auto type = ((token >> 28) & 0x7) | ((token >> 8) & 0x18);
			return {static_cast<register_type>(type), static_cast<std::uint16_t>(token & 0x7FF)};
		}

		void check_parameter(const std::uint32_t token)
		{
			if (!(token & 1u << 31))
			{
				throw std::runtime_error("d3d9 shader has a bad parameter token");
			}

			if (token & (1u << 13))
			{
				throw std::runtime_error("d3d9 shader uses relative addressing");
			}
		}

		destination parse_destination(const std::uint32_t token)
		{
			check_parameter(token);
			if ((token >> 24) & 0xF)
			{
				throw std::runtime_error("d3d9 shader uses a destination shift");
			}

			return {parse_register(token), static_cast<std::uint8_t>((token >> 16) & 0xF), ((token >> 20) & 1) != 0};
		}

		source parse_source(const std::uint32_t token)
		{
			check_parameter(token);

			source result{};
			result.reg = parse_register(token);
			for (auto i = 0u; i < 4; i++)
			{
				result.swizzle[i] = (token >> (16 + i * 2)) & 0x3;
			}

			switch ((token >> 24) & 0xF)
			{
			case 0:
				break;
			case 1:
				result.negate = true;
				break;
			case 11:
				result.absolute = true;
				break;
			case 12:
				result.absolute = true;
				result.negate = true;
				break;
			default:
				throw std::runtime_error("d3d9 shader uses an unknown source modifier");
			}

			return result;
		}

		bool has_destination(const opcode op)
		{
			switch (op)
			{
			case opcode::nop:
			case opcode::rep:
			case opcode::endrep:
			case opcode::if_:
			case opcode::ifc:
			case opcode::else_:
			case opcode::endif:
			case opcode::break_:
			case opcode::breakc:
			case opcode::ret:
				return false;
			default:
				return true;
			}
		}

		bool is_supported(const opcode op)
		{
			switch (op)
			{
			case opcode::nop:
			case opcode::mov:
			case opcode::add:
			case opcode::sub:
			case opcode::mad:
			case opcode::mul:
			case opcode::rcp:
			case opcode::rsq:
			case opcode::dp3:
			case opcode::dp4:
			case opcode::min:
			case opcode::max:
			case opcode::slt:
			case opcode::sge:
			case opcode::exp:
			case opcode::log:
			case opcode::lrp:
			case opcode::frc:
			case opcode::pow:
			case opcode::crs:
			case opcode::abs:
			case opcode::nrm:
			case opcode::sincos:
			case opcode::rep:
			case opcode::endrep:
			case opcode::if_:
			case opcode::ifc:
			case opcode::else_:
			case opcode::endif:
			case opcode::break_:
			case opcode::breakc:
			case opcode::ret:
			case opcode::texkill:
			case opcode::texld:
			case opcode::cmp:
			case opcode::dp2add:
			case opcode::dsx:
			case opcode::dsy:
			case opcode::texldd:
			case opcode::texldl:
				return true;
			default:
				return false;
			}
		}

		void parse_declaration(program& result, token_reader& reader)
		{
			const auto semantic = reader.next();
			const auto dest = parse_destination(reader.next());

			if (dest.reg.type == register_type::sampler)
			{
				result.samplers[dest.reg.index] = static_cast<sampler_type>((semantic >> 27) & 0xF);
				return;
			}

			declaration entry{};
			entry.semantic = static_cast<usage>(semantic & 0x1F);
			entry.semantic_index = (semantic >> 16) & 0xF;
			entry.reg = dest.reg;
			entry.mask = dest.mask;

			if (dest.reg.type == register_type::output)
			{
				result.outputs.emplace_back(entry);
				return;
			}

			if (result.is_pixel && result.major < 3) // the register names the semantic
			{
				entry.semantic = dest.reg.type == register_type::address ? usage::texcoord : usage::color;
				entry.semantic_index = static_cast<std::uint8_t>(dest.reg.index);
			}

			result.inputs.emplace_back(entry);
		}

		void add_implicit_outputs(program& result) // shader model 2 names the semantic in the register
		{
			std::map<register_id, std::uint8_t> masks;
			for (const auto& instruction : result.instructions)
			{
				if (instruction.dest && instruction.dest->reg.type != register_type::temp)
				{
					masks[instruction.dest->reg] |= instruction.dest->mask;
				}
			}

			for (const auto& [reg, mask] : masks)
			{
				declaration entry{};
				entry.semantic_index = static_cast<std::uint8_t>(reg.index);
				entry.reg = reg;
				entry.mask = mask;
				switch (reg.type)
				{
				case register_type::rasterizer_output:
					if (reg.index)
					{
						throw std::runtime_error("d3d9 shader writes the fog or the point size");
					}

					entry.semantic = usage::position;
					break;
				case register_type::attribute_output:
					entry.semantic = usage::color;
					break;
				case register_type::output:
					entry.semantic = usage::texcoord;
					break;
				default:
					throw std::runtime_error("d3d9 shader writes an unknown register");
				}

				result.outputs.emplace_back(entry);
			}
		}

		const char* register_name(const register_type type)
		{
			switch (type)
			{
			case register_type::temp:
				return "r";
			case register_type::input:
				return "v";
			case register_type::constant:
				return "c";
			case register_type::address:
				return "t";
			case register_type::rasterizer_output:
				return "oPos";
			case register_type::attribute_output:
				return "oD";
			case register_type::output:
				return "o";
			case register_type::constant_int:
				return "i";
			case register_type::color_output:
				return "oC";
			case register_type::depth_output:
				return "oDepth";
			case register_type::sampler:
				return "s";
			case register_type::misc:
				return "vMisc";
			default:
				return "?";
			}
		}

		const char* opcode_name(const opcode op)
		{
			static const std::unordered_map<opcode, const char*> names
			{
				{opcode::nop, "nop"}, {opcode::mov, "mov"}, {opcode::add, "add"}, {opcode::sub, "sub"}, {opcode::mad, "mad"},
				{opcode::mul, "mul"}, {opcode::rcp, "rcp"}, {opcode::rsq, "rsq"}, {opcode::dp3, "dp3"}, {opcode::dp4, "dp4"},
				{opcode::min, "min"}, {opcode::max, "max"}, {opcode::slt, "slt"}, {opcode::sge, "sge"}, {opcode::exp, "exp"},
				{opcode::log, "log"}, {opcode::lrp, "lrp"}, {opcode::frc, "frc"}, {opcode::pow, "pow"}, {opcode::crs, "crs"},
				{opcode::abs, "abs"}, {opcode::nrm, "nrm"}, {opcode::sincos, "sincos"}, {opcode::rep, "rep"}, {opcode::endrep, "endrep"},
				{opcode::if_, "if"}, {opcode::ifc, "ifc"}, {opcode::else_, "else"}, {opcode::endif, "endif"}, {opcode::break_, "break"},
				{opcode::breakc, "breakc"}, {opcode::ret, "ret"}, {opcode::texkill, "texkill"}, {opcode::texld, "texld"}, {opcode::cmp, "cmp"},
				{opcode::dp2add, "dp2add"}, {opcode::dsx, "dsx"}, {opcode::dsy, "dsy"}, {opcode::texldd, "texldd"}, {opcode::texldl, "texldl"},
			};

			return names.at(op);
		}

		std::string register_text(const register_id& reg)
		{
			return std::format("{}{}", register_name(reg.type), reg.index);
		}

		std::string mask_text(const std::uint8_t mask)
		{
			std::string text = ".";
			for (auto i = 0u; i < 4; i++)
			{
				if ((mask >> i) & 1)
				{
					text += "xyzw"[i];
				}
			}

			return text;
		}

		std::string source_text(const source& source)
		{
			std::string swizzle;
			for (const auto component : source.swizzle)
			{
				swizzle += "xyzw"[component];
			}

			const auto text = std::format("{}.{}", register_text(source.reg), swizzle);
			const auto absolute = source.absolute ? std::format("|{}|", text) : text;
			return source.negate ? "-" + absolute : absolute;
		}
	}

	program parse(const std::span<const std::uint32_t> tokens)
	{
		token_reader reader(tokens);
		const auto version = reader.next();
		const auto type = version >> 16;
		if (type != 0xFFFF && type != 0xFFFE)
		{
			throw std::runtime_error("not a d3d9 shader");
		}

		program result{};
		result.is_pixel = type == 0xFFFF;
		result.major = (version >> 8) & 0xFF;
		result.minor = version & 0xFF;
		if (result.major < 2)
		{
			throw std::runtime_error("d3d9 shader model 1 is not supported");
		}

		while (true)
		{
			const auto token = reader.next();
			const auto op = static_cast<opcode>(token & 0xFFFF);
			if (op == opcode::end)
			{
				if (!result.is_pixel && result.major < 3)
				{
					add_implicit_outputs(result);
				}

				return result;
			}

			if (op == opcode::comment)
			{
				reader.skip((token >> 16) & 0x7FFF);
				continue;
			}

			if (op == opcode::dcl)
			{
				parse_declaration(result, reader);
				continue;
			}

			if (op == opcode::def || op == opcode::defi)
			{
				const auto dest = parse_destination(reader.next());
				for (auto i = 0u; i < 4; i++)
				{
					if (op == opcode::def)
					{
						result.constants[dest.reg.index][i] = std::bit_cast<float>(reader.next());
					}
					else
					{
						result.int_constants[dest.reg.index][i] = static_cast<std::int32_t>(reader.next());
					}
				}

				continue;
			}

			if (!is_supported(op) || (token & (1u << 28))) // predicated
			{
				throw std::runtime_error(std::format("d3d9 shader uses unsupported opcode {}", static_cast<std::uint32_t>(op)));
			}

			instruction entry{};
			entry.op = op;
			entry.control = (token >> 16) & 0xFF;

			auto count = (token >> 24) & 0xF;
			if (count && has_destination(op))
			{
				entry.dest = parse_destination(reader.next());
				count--;
			}

			for (auto i = 0u; i < count; i++)
			{
				entry.sources.emplace_back(parse_source(reader.next()));
			}

			result.instructions.emplace_back(std::move(entry));
		}
	}

	std::uint32_t temp_count(const program& program)
	{
		std::uint32_t count{};
		const auto visit = [&](const register_id& reg)
		{
			if (reg.type == register_type::temp)
			{
				count = std::max<std::uint32_t>(count, reg.index + 1u);
			}
		};

		for (const auto& instruction : program.instructions)
		{
			if (instruction.dest)
			{
				visit(instruction.dest->reg);
			}

			for (const auto& source : instruction.sources)
			{
				visit(source.reg);
			}
		}

		return count;
	}

	std::string dump(const program& program)
	{
		auto text = std::format("{}_{}_{}\n", program.is_pixel ? "ps" : "vs", program.major, program.minor);
		for (const auto& [index, value] : program.constants)
		{
			text += std::format("def c{}, {}, {}, {}, {}\n", index, value[0], value[1], value[2], value[3]);
		}

		const auto dump_declarations = [&](const std::vector<declaration>& declarations)
		{
			for (const auto& entry : declarations)
			{
				text += std::format("dcl_{}_{} {}{}\n", static_cast<std::uint32_t>(entry.semantic), entry.semantic_index,
					register_text(entry.reg), mask_text(entry.mask));
			}
		};

		dump_declarations(program.inputs);
		dump_declarations(program.outputs);
		for (const auto& [index, type] : program.samplers)
		{
			text += std::format("dcl_{} s{}\n", type == sampler_type::texture_2d ? "2d" : type == sampler_type::texture_cube ? "cube" : "volume", index);
		}

		for (const auto& instruction : program.instructions)
		{
			text += opcode_name(instruction.op);
			if (instruction.control)
			{
				text += std::format("_{}", instruction.control);
			}

			auto separator = " ";
			if (instruction.dest)
			{
				text += std::format("{}{}{}{}", instruction.dest->saturate ? "_sat" : "", separator, register_text(instruction.dest->reg),
					mask_text(instruction.dest->mask));
				separator = ", ";
			}

			for (const auto& source : instruction.sources)
			{
				text += separator + source_text(source);
				separator = ", ";
			}

			text += "\n";
		}

		return text;
	}
}
