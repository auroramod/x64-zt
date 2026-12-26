#include <std_include.hpp>

#include "sm3_to_dxbc.hpp"

namespace sm3_to_dxbc
{
	namespace
	{
		using alys::shader::assembler;
		using d3d9_shader::opcode;
		using d3d9_shader::register_type;

		constexpr auto float_limit = std::numeric_limits<float>::max();

		dxbc::operand_t select(const dxbc::operand_t& operand, const std::array<std::uint8_t, 4>& swizzle)
		{
			return alys::shader::operand_proxy(operand).select(swizzle[0] + 1u, swizzle[1] + 1u, swizzle[2] + 1u, swizzle[3] + 1u).swz();
		}

		dxbc::operand_t masked(const dxbc::operand_t& operand, const std::uint8_t mask)
		{
			std::array<std::uint32_t, 4> components{};
			for (auto i = 0u, count = 0u; i < 4; i++)
			{
				if ((mask >> i) & 1)
				{
					components[count++] = i + 1;
				}
			}

			return alys::shader::operand_proxy(operand).select(components[0], components[1], components[2], components[3]).mask();
		}

		dxbc::operand_t scalar(const dxbc::operand_t& operand, const std::uint8_t component)
		{
			return alys::shader::operand_proxy(operand).select(component + 1u).scalar();
		}

		dxbc::operand_t literal(const float value)
		{
			return asm_::l(value, value, value, value);
		}

		float swizzled_literal(const std::array<float, 4>& values, const d3d9_shader::source& source, const std::uint32_t component)
		{
			auto value = values[source.swizzle[component]];
			value = source.absolute ? std::abs(value) : value;
			return source.negate ? -value : value;
		}

		dxbc::operand_t swizzled_literal(const std::array<float, 4>& values, const d3d9_shader::source& source)
		{
			return asm_::l(swizzled_literal(values, source, 0), swizzled_literal(values, source, 1), swizzled_literal(values, source, 2),
				swizzled_literal(values, source, 3));
		}

		std::uint32_t resource_dimension(const d3d9_shader::sampler_type type)
		{
			switch (type)
			{
			case d3d9_shader::sampler_type::texture_2d:
				return asm_::texture2d;
			case d3d9_shader::sampler_type::texture_cube:
				return asm_::texturecube;
			case d3d9_shader::sampler_type::texture_volume:
				return asm_::texture3d;
			default:
				throw std::runtime_error("d3d9 shader has an unknown sampler type");
			}
		}

		const d3d9_shader::declaration* find_declaration(const std::vector<d3d9_shader::declaration>& declarations, const d3d9_shader::register_id& reg,
			const std::uint8_t mask)
		{
			const auto entry = std::ranges::find_if(declarations, [&](const d3d9_shader::declaration& declaration)
			{
				return declaration.reg == reg && (declaration.mask & mask);
			});

			return entry != declarations.end() ? &*entry : nullptr;
		}

		class translator
		{
		public:
			translator(const d3d9_shader::program& program, const bindings& bindings)
				: program_(program)
				, bindings_(bindings)
				, scratch_(bindings.first_temp + d3d9_shader::temp_count(program))
				, texcoord_decodes_(program.is_pixel ? std::map<std::size_t, texcoord_decode>{} : find_texcoord_decodes(program))
			{
			}

			fragment run()
			{
				this->next_temp_ = this->scratch_ + 3;
				for (std::size_t i = 0; i < this->program_.instructions.size(); i++)
				{
					const auto& instruction = this->program_.instructions[i];
					auto code = dxbc::assemble([&](assembler& a)
					{
						if (const auto decode = this->texcoord_decodes_.find(i); decode != this->texcoord_decodes_.end())
						{
							this->emit_texcoord(a, instruction, decode->second);
						}
						else if (!this->program_.is_pixel && is_unit_vector_decode(this->program_, instruction))
						{
							this->emit_unit_vector(a, instruction);
						}
						else
						{
							this->emit(a, instruction);
						}
					});

					if (instruction.dest && (instruction.dest->saturate || instruction.dest->reg.type == register_type::attribute_output))
					{
						code.back().opcode.controls |= D3D10_SB_INSTRUCTION_SATURATE_MASK >> 11;
					}

					std::ranges::move(code, std::back_inserter(this->result_.code));
				}

				this->result_.next_temp = this->next_temp_;
				return std::move(this->result_);
			}

		private:
			const d3d9_shader::program& program_;
			const bindings& bindings_;
			std::uint32_t scratch_;
			std::uint32_t next_temp_{};
			std::map<std::size_t, texcoord_decode> texcoord_decodes_;
			std::vector<std::uint32_t> loop_counters_;
			fragment result_{};

			dxbc::operand_t scratch(const std::uint32_t index = 0) const
			{
				return asm_::r(this->scratch_ + index);
			}

			const d3d9_shader::declaration* find_input(const d3d9_shader::source& source) const
			{
				for (const auto component : source.swizzle)
				{
					if (const auto declaration = find_declaration(this->program_.inputs, source.reg, static_cast<std::uint8_t>(1 << component)))
					{
						return declaration;
					}
				}

				return nullptr;
			}

			dxbc::operand_t input(const semantic& semantic) const
			{
				const auto entry = this->bindings_.inputs.find(semantic);
				if (entry == this->bindings_.inputs.end())
				{
					throw std::runtime_error(std::format("input semantic {} {} is not bound", static_cast<std::uint32_t>(semantic.first), semantic.second));
				}

				return entry->second;
			}

			dxbc::operand_t source(const d3d9_shader::source& source) const
			{
				dxbc::operand_t base;
				switch (source.reg.type)
				{
				case register_type::temp:
					base = asm_::r(this->bindings_.first_temp + source.reg.index);
					break;
				case register_type::input:
				case register_type::address:
				{
					const auto declaration = this->find_input(source);
					if (!declaration)
					{
						throw std::runtime_error(std::format("input register {} is not declared", source.reg.index));
					}

					base = this->input({declaration->semantic, declaration->semantic_index});
					break;
				}
				case register_type::constant:
				{
					const auto constant = this->program_.constants.find(source.reg.index);
					if (constant != this->program_.constants.end())
					{
						return swizzled_literal(constant->second, source);
					}

					const auto bound = this->bindings_.constants.find(source.reg.index);
					if (bound == this->bindings_.constants.end())
					{
						throw std::runtime_error(std::format("constant c{} is not bound", source.reg.index));
					}

					if (const auto row = std::get_if<dxbc::literal_row>(&bound->second))
					{
						return swizzled_literal(std::bit_cast<std::array<float, 4>>(*row), source);
					}

					base = std::get<dxbc::operand_t>(bound->second);
					break;
				}
				default:
					throw std::runtime_error(std::format("source register type {} is not supported", static_cast<std::uint32_t>(source.reg.type)));
				}

				alys::shader::operand_proxy::with_components operand = select(base, source.swizzle);
				if (source.absolute)
				{
					operand = operand.abs();
				}

				return source.negate ? operand.neg() : operand;
			}

			dxbc::operand_t dest(const d3d9_shader::instruction& instruction) const
			{
				const auto& dest = *instruction.dest;
				switch (dest.reg.type)
				{
				case register_type::temp:
					return masked(asm_::r(this->bindings_.first_temp + dest.reg.index), dest.mask);
				case register_type::color_output:
					if (dest.reg.index || !this->bindings_.color)
					{
						throw std::runtime_error(std::format("color output {} is not bound", dest.reg.index));
					}

					return masked(*this->bindings_.color, dest.mask);
				case register_type::output:
				case register_type::rasterizer_output:
				case register_type::attribute_output:
				{
					const auto declaration = find_declaration(this->program_.outputs, dest.reg, dest.mask);
					if (!declaration)
					{
						throw std::runtime_error(std::format("output register {} is not declared", dest.reg.index));
					}

					return masked(this->bindings_.outputs.at({declaration->semantic, declaration->semantic_index}), dest.mask);
				}
				default:
					throw std::runtime_error(std::format("destination register type {} is not supported", static_cast<std::uint32_t>(dest.reg.type)));
				}
			}

			void emit_texcoord(assembler& a, const d3d9_shader::instruction& instruction, const texcoord_decode& decode) const
			{
				const alys::shader::operand_proxy::with_components texcoord = select(this->input({d3d9_shader::usage::texcoord, std::uint8_t{}}), decode.components);
				const dxbc::operand_t value = decode.is_negative ? texcoord.neg() : texcoord;
				if (decode.has_offset)
				{
					a.add(this->dest(instruction), value, this->source(instruction.sources[2]));
				}
				else
				{
					a.mov(this->dest(instruction), value);
				}
			}

			void emit_unit_vector(assembler& a, const d3d9_shader::instruction& instruction) const // the length goes to w
			{
				const auto value = masked(asm_::r(this->bindings_.first_temp + instruction.dest->reg.index), 0xF);
				const alys::shader::operand_proxy temp = asm_::r(this->bindings_.first_temp + instruction.dest->reg.index);
				a.mad(masked(value, 0x7), this->source({instruction.sources[0].reg, {0, 1, 2, 0}}), asm_::l(2.0f, 2.0f, 2.0f, 0.0f), asm_::l(-1.0f, -1.0f, -1.0f, 0.0f));
				a.dp3(masked(value, 0x8), temp.select("xyzx"), temp.select("xyzx"));
				a.rsq(masked(value, 0x8), temp.select("wwww"));
			}

			void emit_sample(assembler& a, const d3d9_shader::instruction& instruction)
			{
				const auto sampler_index = instruction.sources[1].reg.index;
				const auto binding = this->bindings_.samplers.find(sampler_index);
				if (binding == this->bindings_.samplers.end())
				{
					throw std::runtime_error(std::format("sampler s{} is not bound", sampler_index));
				}

				const auto& [texture, sampler, comparison, adapt, value] = binding->second;
				if (value)
				{
					a.mov(masked(this->scratch(), 0xF), select(*value, {0, 1, 2, 3}));
					if (adapt)
					{
						adapt(a, this->scratch_);
					}

					a.mov(this->dest(instruction), select(this->scratch(), {0, 1, 2, 3}));
					return;
				}

				const auto dimension = resource_dimension(this->program_.samplers.at(sampler_index));
				this->result_.used.textures[texture] = dimension;
				this->result_.used.samplers[sampler] = comparison;

				auto coords = this->source(instruction.sources[0]);
				const auto is_projected = instruction.op == opcode::texld && instruction.control == static_cast<std::uint8_t>(d3d9_shader::sample_mode::project);
				if (is_projected)
				{
					auto divisor = instruction.sources[0];
					divisor.swizzle.fill(divisor.swizzle[3]);
					a.div(masked(this->scratch(1), 0x7), coords, this->source(divisor));
					coords = select(this->scratch(1), {0, 1, 2, 0});
				}

				const auto set_resource = [&]
				{
					a.set_resource_dimension(dimension);
					a.set_resource_return_type(asm_::t_float, asm_::t_float, asm_::t_float, asm_::t_float);
				};

				const auto dest = this->dest(instruction);
				const alys::shader::operand_proxy resource = asm_::t(texture);
				if (comparison)
				{
					a.mov(masked(this->scratch(1), 0x7), coords);
					set_resource();
					a.sample_c_lz_indexable(masked(this->scratch(), 0x1), select(this->scratch(1), {0, 1, 0, 0}), resource.select("xxxx"), asm_::s(sampler),
						scalar(this->scratch(1), 2));
					a.mov(dest, select(this->scratch(), {0, 0, 0, 0}));
					return;
				}

				const auto target = adapt ? masked(this->scratch(), 0xF) : dest;
				const auto is_biased = instruction.op == opcode::texld && instruction.control == static_cast<std::uint8_t>(d3d9_shader::sample_mode::bias);
				if (instruction.op == opcode::texldl || is_biased)
				{
					a.mov(masked(this->scratch(1), 0xF), coords);
					set_resource();
					const auto address = select(this->scratch(1), {0, 1, 2, 0});
					if (is_biased)
					{
						a.sample_b_indexable(target, address, resource.select("xyzw"), asm_::s(sampler), scalar(this->scratch(1), 3));
					}
					else
					{
						a.sample_l_indexable(target, address, resource.select("xyzw"), asm_::s(sampler), scalar(this->scratch(1), 3));
					}
				}
				else if (instruction.op == opcode::texldd)
				{
					const auto x_derivatives = this->source(instruction.sources[2]);
					const auto y_derivatives = this->source(instruction.sources[3]);
					set_resource();
					a.sample_d_indexable(target, coords, resource.select("xyzw"), asm_::s(sampler), x_derivatives, y_derivatives);
				}
				else
				{
					set_resource();
					a.sample_indexable(target, coords, resource.select("xyzw"), asm_::s(sampler));
				}

				if (adapt)
				{
					adapt(a, this->scratch_);
					a.mov(dest, select(this->scratch(), {0, 1, 2, 3}));
				}
			}

			void emit_comparison(assembler& a, const d3d9_shader::instruction& instruction) const
			{
				const auto left = this->source(instruction.sources[0]);
				const auto right = this->source(instruction.sources[1]);
				const auto result = masked(this->scratch(), 0x1);
				switch (static_cast<d3d9_shader::comparison>(instruction.control & 0x7))
				{
				case d3d9_shader::comparison::greater:
					a.lt(result, right, left);
					break;
				case d3d9_shader::comparison::equal:
					a.eq(result, left, right);
					break;
				case d3d9_shader::comparison::greater_equal:
					a.ge(result, left, right);
					break;
				case d3d9_shader::comparison::less:
					a.lt(result, left, right);
					break;
				case d3d9_shader::comparison::not_equal:
					a.ne(result, left, right);
					break;
				case d3d9_shader::comparison::less_equal:
					a.ge(result, right, left);
					break;
				default:
					throw std::runtime_error("d3d9 shader has an unknown comparison");
				}
			}

			void emit_repeat(assembler& a, const d3d9_shader::instruction& instruction)
			{
				const auto count = this->program_.int_constants.find(instruction.sources[0].reg.index);
				if (instruction.sources[0].reg.type != register_type::constant_int || count == this->program_.int_constants.end())
				{
					throw std::runtime_error("d3d9 shader repeats with an unknown count");
				}

				const auto counter = this->next_temp_++;
				this->loop_counters_.emplace_back(counter);
				a.mov(masked(asm_::r(counter), 0x1), dxbc::uint_literal(0));
				a.loop();
				a.uge(masked(asm_::r(counter), 0x2), select(asm_::r(counter), {0, 0, 0, 0}), dxbc::uint_literal(count->second[0]));
				a.breakc_nz(scalar(asm_::r(counter), 1));
				a.iadd(masked(asm_::r(counter), 0x1), select(asm_::r(counter), {0, 0, 0, 0}), dxbc::uint_literal(1));
			}

			void emit_sincos(assembler& a, const d3d9_shader::instruction& instruction) const
			{
				const auto mask = instruction.dest->mask;
				a.sincos(masked(this->scratch(), 0x2), masked(this->scratch(), 0x1), this->source(instruction.sources[0]));
				a.mov(masked(this->dest(instruction), mask & 0x3), select(this->scratch(), {0, 1, 0, 0}));
			}

			void emit(assembler& a, const d3d9_shader::instruction& instruction)
			{
				const auto dest = instruction.dest && instruction.op != opcode::texkill ? this->dest(instruction) : dxbc::operand_t{};
				const auto source = [&](const std::size_t index)
				{
					return this->source(instruction.sources[index]);
				};

				const auto scratch = select(this->scratch(), {0, 1, 2, 3});
				const auto scratch_all = masked(this->scratch(), 0xF);
				switch (instruction.op)
				{
				case opcode::nop:
					break;
				case opcode::mov:
					a.mov(dest, source(0));
					break;
				case opcode::add:
					a.add(dest, source(0), source(1));
					break;
				case opcode::sub:
					a.add(dest, source(0), dxbc::negate(source(1)));
					break;
				case opcode::mad:
					a.mad(dest, source(0), source(1), source(2));
					break;
				case opcode::mul:
					a.mul(dest, source(0), source(1));
					break;
				case opcode::rcp: // d3d9 gives the largest float for 0
					a.div(scratch_all, literal(1.0f), source(0));
					a.max(scratch_all, scratch, literal(-float_limit));
					a.min(dest, scratch, literal(float_limit));
					break;
				case opcode::rsq:
				{
					auto value = instruction.sources[0];
					value.absolute = true;
					value.negate = false;
					a.rsq(scratch_all, this->source(value));
					a.min(dest, scratch, literal(float_limit));
					break;
				}
				case opcode::dp3:
					a.dp3(dest, source(0), source(1));
					break;
				case opcode::dp4:
					a.dp4(dest, source(0), source(1));
					break;
				case opcode::min:
					a.min(dest, source(0), source(1));
					break;
				case opcode::max:
					a.max(dest, source(0), source(1));
					break;
				case opcode::slt:
					a.lt(scratch_all, source(0), source(1));
					a.and_(dest, scratch, literal(1.0f));
					break;
				case opcode::sge:
					a.ge(scratch_all, source(0), source(1));
					a.and_(dest, scratch, literal(1.0f));
					break;
				case opcode::exp:
					a.exp(dest, source(0));
					break;
				case opcode::log:
				{
					auto value = instruction.sources[0];
					value.absolute = true;
					value.negate = false;
					a.log(scratch_all, this->source(value));
					a.max(dest, scratch, literal(-float_limit));
					break;
				}
				case opcode::lrp:
					a.add(scratch_all, source(1), dxbc::negate(source(2)));
					a.mad(dest, source(0), scratch, source(2));
					break;
				case opcode::frc:
					a.frc(dest, source(0));
					break;
				case opcode::pow:
				{
					auto value = instruction.sources[0];
					value.absolute = true;
					value.negate = false;
					a.log(scratch_all, this->source(value));
					a.max(scratch_all, scratch, literal(-float_limit));
					a.mul(scratch_all, scratch, source(1));
					a.exp(dest, scratch);
					break;
				}
				case opcode::crs:
				{
					const auto rotate = [&](d3d9_shader::source value, const std::array<std::uint8_t, 4>& order)
					{
						const auto swizzle = value.swizzle;
						for (auto i = 0u; i < 4; i++)
						{
							value.swizzle[i] = swizzle[order[i]];
						}

						return this->source(value);
					};

					a.mul(scratch_all, rotate(instruction.sources[0], {2, 0, 1, 0}), rotate(instruction.sources[1], {1, 2, 0, 0}));
					a.mad(dest, rotate(instruction.sources[0], {1, 2, 0, 0}), rotate(instruction.sources[1], {2, 0, 1, 0}), dxbc::negate(scratch));
					break;
				}
				case opcode::abs:
				{
					auto value = instruction.sources[0];
					value.absolute = true;
					value.negate = false;
					a.mov(dest, this->source(value));
					break;
				}
				case opcode::nrm:
					a.dp3(scratch_all, source(0), source(0));
					a.rsq(scratch_all, scratch);
					a.min(scratch_all, scratch, literal(float_limit));
					a.mul(dest, scratch, source(0));
					break;
				case opcode::sincos:
					this->emit_sincos(a, instruction);
					break;
				case opcode::rep:
					this->emit_repeat(a, instruction);
					break;
				case opcode::endrep:
					this->loop_counters_.pop_back();
					a.endloop();
					break;
				case opcode::ifc:
					this->emit_comparison(a, instruction);
					a.if_nz(scalar(this->scratch(), 0));
					break;
				case opcode::else_:
					a.else_();
					break;
				case opcode::endif:
					a.endif();
					break;
				case opcode::break_:
					a.break_();
					break;
				case opcode::breakc:
					this->emit_comparison(a, instruction);
					a.breakc_nz(scalar(this->scratch(), 0));
					break;
				case opcode::texkill:
				{
					const d3d9_shader::source value{instruction.dest->reg, {0, 1, 2, 2}};
					a.lt(masked(this->scratch(), 0x7), this->source(value), literal(0.0f));
					a.or_(masked(this->scratch(), 0x1), select(this->scratch(), {0, 0, 0, 0}), select(this->scratch(), {1, 1, 1, 1}));
					a.or_(masked(this->scratch(), 0x1), select(this->scratch(), {0, 0, 0, 0}), select(this->scratch(), {2, 2, 2, 2}));
					a.discard_nz(scalar(this->scratch(), 0));
					break;
				}
				case opcode::texld:
				case opcode::texldl:
				case opcode::texldd:
					this->emit_sample(a, instruction);
					break;
				case opcode::cmp:
					a.ge(scratch_all, source(0), literal(0.0f));
					a.movc(dest, scratch, source(1), source(2));
					break;
				case opcode::dp2add:
					a.dp2(scratch_all, source(0), source(1));
					a.add(dest, scratch, source(2));
					break;
				case opcode::dsx:
					a.deriv_rtx(dest, source(0));
					break;
				case opcode::dsy:
					a.deriv_rty(dest, source(0));
					break;
				default:
					throw std::runtime_error(std::format("d3d9 opcode {} is not supported", static_cast<std::uint32_t>(instruction.op)));
				}
			}
		};

		class texcoord_evaluator // runs the instructions that depend only on the packed texcoord
		{
		public:
			explicit texcoord_evaluator(const d3d9_shader::program& program)
				: program_(program)
			{
			}

			std::map<std::size_t, texcoord_decode> find()
			{
				std::map<std::size_t, texcoord_decode> decodes;
				for (std::size_t i = 0; i < this->program_.instructions.size() && this->program_.instructions[i].dest; i++)
				{
					if (const auto decode = this->evaluate(this->program_.instructions[i]))
					{
						decodes[i] = *decode;
					}
				}

				return decodes;
			}

		private:
			static constexpr std::array<float, 4> packed_values{0.0f, 181.0f, 224.0f, 66.0f}; // half floats -0.3125, 3.4375
			static constexpr std::array<float, 2> unpacked_values{3.4375f, -0.3125f};

			const d3d9_shader::program& program_;
			std::map<std::pair<std::uint16_t, std::uint8_t>, float> temps_;

			std::optional<float> read(const d3d9_shader::source& source, const std::uint32_t component) const
			{
				const auto selected = source.swizzle[component];
				std::optional<float> value;
				if (source.reg.type == register_type::temp)
				{
					const auto temp = this->temps_.find({source.reg.index, selected});
					value = temp != this->temps_.end() ? std::optional(temp->second) : std::nullopt;
				}
				else if (source.reg.type == register_type::constant)
				{
					const auto constant = this->program_.constants.find(source.reg.index);
					value = constant != this->program_.constants.end() ? std::optional(constant->second[selected]) : std::nullopt;
				}
				else if (source.reg.type == register_type::input)
				{
					const auto declaration = find_declaration(this->program_.inputs, source.reg, 0xF);
					if (declaration && declaration->semantic == d3d9_shader::usage::texcoord && !declaration->semantic_index)
					{
						value = packed_values[selected];
					}
				}

				if (value && source.absolute)
				{
					value = std::abs(*value);
				}

				return value && source.negate ? std::optional(-*value) : value;
			}

			static std::optional<float> compute(const opcode op, const std::array<float, 3>& values)
			{
				switch (op)
				{
				case opcode::mov:
					return values[0];
				case opcode::add:
					return values[0] + values[1];
				case opcode::mul:
					return values[0] * values[1];
				case opcode::mad:
					return values[0] * values[1] + values[2];
				case opcode::frc:
					return values[0] - std::floor(values[0]);
				case opcode::exp:
					return std::exp2(values[0]);
				default:
					return std::nullopt;
				}
			}

			static std::optional<texcoord_decode> match(const std::map<std::uint8_t, float>& values, const bool has_offset)
			{
				for (const auto sign : {1.0f, -1.0f})
				{
					texcoord_decode decode{{}, sign < 0.0f, has_offset};
					const auto is_decoded = std::ranges::all_of(values, [&](const auto& entry)
					{
						const auto expected = std::ranges::find_if(unpacked_values, [&](const float value)
						{
							return std::abs(value * sign - entry.second) < 0.0001f;
						});
						decode.components[entry.first] = static_cast<std::uint8_t>(expected - unpacked_values.begin());
						return expected != unpacked_values.end();
					});

					if (is_decoded)
					{
						return decode;
					}
				}

				return std::nullopt;
			}

			std::optional<texcoord_decode> evaluate(const d3d9_shader::instruction& instruction)
			{
				const auto has_offset = instruction.op == opcode::mad && instruction.sources[2].reg.type == register_type::constant;
				std::map<std::uint8_t, float> results;
				std::map<std::uint8_t, float> unbiased_results;
				for (std::uint8_t i = 0; i < 4; i++)
				{
					if (!((instruction.dest->mask >> i) & 1))
					{
						continue;
					}

					std::array<float, 3> values{};
					std::size_t known_count = 0;
					while (known_count < std::min(instruction.sources.size(), values.size()))
					{
						const auto value = this->read(instruction.sources[known_count], i);
						if (!value)
						{
							break;
						}
						values[known_count++] = *value;
					}

					if (const auto result = known_count == instruction.sources.size() ? compute(instruction.op, values) : std::nullopt)
					{
						results[i] = *result;
					}

					if (has_offset && known_count >= 2)
					{
						unbiased_results[i] = values[0] * values[1];
					}
				}

				const auto& candidates = has_offset ? unbiased_results : results;
				const auto is_complete = !candidates.empty() && candidates.size() == static_cast<std::size_t>(std::popcount(instruction.dest->mask));
				const auto decode = is_complete ? match(candidates, has_offset) : std::nullopt;

				if (instruction.dest->reg.type == register_type::temp)
				{
					for (std::uint8_t i = 0; i < 4; i++)
					{
						if ((instruction.dest->mask >> i) & 1)
						{
							this->temps_.erase({instruction.dest->reg.index, i});
						}
					}

					if (!decode)
					{
						for (const auto& [component, value] : results)
						{
							this->temps_[{instruction.dest->reg.index, component}] = value;
						}
					}
				}

				return decode;
			}
		};

		std::uint8_t get_address_mask(const dxbc::instruction_t& instruction)
		{
			const auto& extensions = instruction.opcode.extensions;
			const auto resource = std::ranges::find(extensions, D3D11_SB_EXTENDED_OPCODE_RESOURCE_DIM, [](const auto& extension) { return extension.type; });
			if (resource == extensions.end())
			{
				return 0;
			}

			return resource->values[0] == asm_::texture2d ? 0x3 : 0x7;
		}

		std::map<std::uint32_t, std::uint8_t> collect_masks(const dxbc::instruction_list& code, const std::uint32_t type)
		{
			std::map<std::uint32_t, std::uint8_t> masks;
			for (const auto& instruction : code)
			{
				const auto address = get_address_mask(instruction);
				std::uint8_t written{};
				for (const auto& operand : instruction.operands)
				{
					if (dxbc::is_destination(operand))
					{
						written |= operand.components.mask;
					}

					if (operand.type == type)
					{
						masks[operand.indices[0].value.uint32] |= dxbc::is_destination(operand) ? operand.components.mask
							: dxbc::read_components(operand, address ? address : written, instruction.opcode.type);
					}

					for (const auto& index : operand.indices)
					{
						if (index.extra_operand && index.extra_operand->type == type)
						{
							masks[index.extra_operand->indices[0].value.uint32] |= dxbc::read_components(*index.extra_operand, 0x1, D3D10_SB_OPCODE_MOV);
						}
					}
				}
			}

			return masks;
		}

		alys::shader::system_value_type system_value(const std::string& name, const bool is_vertex_input)
		{
			if (name == "SV_POSITION" && !is_vertex_input)
			{
				return alys::shader::POS;
			}

			return name == "SV_InstanceID" ? alys::shader::INSTID : alys::shader::NONE;
		}

		std::string mask_name(const std::uint8_t mask)
		{
			std::string name;
			for (auto i = 0u; i < 4; i++)
			{
				if ((mask >> i) & 1)
				{
					name += "xyzw"[i];
				}
			}

			return name;
		}

		void declare_inputs(alys::shader::shader_object& shader, const std::vector<signature_entry>& inputs, const std::map<std::uint32_t, std::uint8_t>& reads,
			const bool is_vertex)
		{
			auto a = shader.get_assembler();
			shader.get_signatures()[alys::shader::chunk_isgn] = {}; // needs an empty chunk
			for (const auto& input : inputs)
			{
				const auto read = reads.find(input.register_);
				const auto mask = static_cast<std::uint8_t>(read != reads.end() ? read->second & input.mask : 0);
				const auto is_instance = input.name == "SV_InstanceID";
				shader.add_input(input.name, input.semantic_index, mask_name(input.mask), input.register_, system_value(input.name, is_vertex),
					is_instance ? alys::shader::format_uint : alys::shader::format_float, mask_name(mask));

				if (!mask)
				{
					continue;
				}

				const auto operand = masked(asm_::v(input.register_), mask);
				if (is_instance)
				{
					a.dcl_input_sgv(operand, asm_::instance_id);
				}
				else if (is_vertex)
				{
					a.dcl_input(operand);
				}
				else if (input.name == "SV_POSITION")
				{
					a.dcl_input_ps_siv(operand, asm_::position, asm_::linear_noperspective_centroid);
				}
				else
				{
					a.dcl_input_ps(operand, asm_::linear_centroid);
				}
			}
		}

		void declare_outputs(alys::shader::shader_object& shader, const std::vector<signature_entry>& outputs, const bool is_vertex)
		{
			auto a = shader.get_assembler();
			for (const auto& output : outputs)
			{
				shader.add_output(output.name, output.semantic_index, mask_name(output.mask), output.register_, system_value(output.name, false),
					alys::shader::format_float, mask_name(static_cast<std::uint8_t>(~output.mask & 0xF)));

				const auto operand = masked(asm_::o(output.register_), output.mask);
				if (is_vertex && output.name == "SV_POSITION")
				{
					a.dcl_output_siv(operand, asm_::position);
				}
				else
				{
					a.dcl_output(operand);
				}
			}
		}

		std::vector<signature_entry> sort_by_register(std::vector<signature_entry> entries)
		{
			std::ranges::sort(entries, {}, &signature_entry::register_);
			return entries;
		}

		void clear_unwritten_outputs(dxbc::instruction_list& code, const std::vector<signature_entry>& outputs)
		{
			const auto writes = collect_masks(code, D3D10_SB_OPERAND_TYPE_OUTPUT);
			for (const auto& output : outputs)
			{
				const auto written = writes.find(output.register_);
				const auto missing = static_cast<std::uint8_t>(output.mask & ~(written != writes.end() ? written->second : 0));
				if (missing)
				{
					std::ranges::move(dxbc::assemble([&](assembler& a)
					{
						a.mov(masked(asm_::o(output.register_), missing), literal(0.0f));
					}), std::back_inserter(code));
				}
			}
		}
	}

	std::map<std::size_t, texcoord_decode> find_texcoord_decodes(const d3d9_shader::program& program)
	{
		return texcoord_evaluator(program).find();
	}

	bool is_unit_vector_decode(const d3d9_shader::program& program, const d3d9_shader::instruction& instruction)
	{
		if (instruction.op != opcode::mad || instruction.dest->mask != 0xF || instruction.dest->reg.type != register_type::temp
			|| instruction.sources[0].reg.type != register_type::input)
		{
			return false;
		}

		const auto matches = [&](const d3d9_shader::source& source, const std::array<float, 4>& expected)
		{
			const auto constant = source.reg.type == register_type::constant ? program.constants.find(source.reg.index) : program.constants.end();
			if (constant == program.constants.end())
			{
				return false;
			}

			for (auto i = 0u; i < 4; i++)
			{
				if (std::abs(swizzled_literal(constant->second, source, i) - expected[i]) > 0.00001f)
				{
					return false;
				}
			}

			return true;
		};

		return matches(instruction.sources[1], {1.0f / 127.0f, 1.0f / 127.0f, 1.0f / 127.0f, 1.0f / 255.0f})
			&& matches(instruction.sources[2], {-1.0f, -1.0f, -1.0f, 192.0f / 255.0f});
	}

	fragment translate(const d3d9_shader::program& program, const bindings& bindings)
	{
		return translator(program, bindings).run();
	}

	void merge(resources& target, const resources& source)
	{
		for (const auto& [slot, dimension] : source.textures)
		{
			if (target.textures.try_emplace(slot, dimension).first->second != dimension)
			{
				throw std::runtime_error(std::format("texture slot {} has two dimensions", slot));
			}
		}

		for (const auto& [slot, comparison] : source.samplers)
		{
			if (target.samplers.try_emplace(slot, comparison).first->second != comparison)
			{
				throw std::runtime_error(std::format("sampler slot {} has two modes", slot));
			}
		}
	}

	std::string build(const alys::shader::shader_type type, const program_layout& layout, dxbc::instruction_list code, const resources& used,
		const std::string& name)
	{
		const auto is_vertex = type == alys::shader::vertexshader;
		clear_unwritten_outputs(code, layout.outputs);
		std::ranges::move(dxbc::assemble([](assembler& a)
		{
			a.ret();
		}), std::back_inserter(code));

		dxbc::remove_dead_code(code);
		dxbc::compact_temps(code);
		dxbc::check_operands(code, name);

		const auto usage = dxbc::collect_usage(code);
		alys::shader::shader_object shader(type);
		auto a = shader.get_assembler();
		a.dcl_globalFlags(asm_::refactoring_allowed);
		for (const auto& [buffer, rows] : usage.rows)
		{
			if (!usage.whole_buffers.contains(buffer))
			{
				a.dcl_constantbuffer(asm_::cb(buffer, *rows.rbegin() + 1), asm_::immediate_indexed);
			}
		}

		for (const auto buffer : usage.whole_buffers)
		{
			a.dcl_constantbuffer(asm_::cb(buffer, layout.buffer_sizes.at(buffer)), asm_::dynamic_indexed);
		}

		for (const auto slot : usage.samplers)
		{
			a.dcl_sampler(asm_::s(slot), used.samplers.at(slot) ? asm_::mode_comparison : asm_::mode_default);
		}

		for (const auto slot : usage.textures)
		{
			a.dcl_resource(asm_::t(slot), used.textures.at(slot), dxbc::float4_type);
		}

		declare_inputs(shader, sort_by_register(layout.inputs), collect_masks(code, D3D10_SB_OPERAND_TYPE_INPUT), is_vertex);
		declare_outputs(shader, sort_by_register(layout.outputs), is_vertex);
		shader.get_signatures()[alys::shader::chunk_osgn]; // required, can be empty

		const auto temps = collect_masks(code, D3D10_SB_OPERAND_TYPE_TEMP);
		if (!temps.empty())
		{
			a.dcl_temps(temps.rbegin()->first + 1);
		}

		for (const auto& instruction : code)
		{
			a(instruction);
		}

		auto program = shader.serialize();
		dxbc::check_program(program, name);
		return program;
	}
}
