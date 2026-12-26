#include <std_include.hpp>
#include "pixelshader.hpp"
#include "vertexshader.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			using alys::shader::assembler;

			constexpr auto display_gamma = 2.2f;
			constexpr auto srgb_exponent = 2.4f;
			constexpr auto srgb_offset = 0.055f;
			constexpr auto blend_background = 0.25f; // assumed scene brightness

			const sm3_to_dxbc::semantic position_semantic{d3d9_shader::usage::position, std::uint8_t{0}};
			const sm3_to_dxbc::semantic shadow_semantic{d3d9_shader::usage::texcoord, std::uint8_t{4}};
			const sm3_to_dxbc::semantic world_position_semantic{d3d9_shader::usage::texcoord, std::uint8_t{5}};

			dxbc::operand_t swizzled(const dxbc::operand_t& operand, const char* components = "xyzw")
			{
				return alys::shader::operand_proxy(operand).select(components).swz();
			}

			dxbc::operand_t masked(const dxbc::operand_t& operand, const char* components)
			{
				return alys::shader::operand_proxy(operand).select(components).mask();
			}

			dxbc::operand_t scalar(const dxbc::operand_t& operand, const char* component)
			{
				return alys::shader::operand_proxy(operand).select(component).scalar();
			}

			dxbc::operand_t temp(const std::uint32_t index)
			{
				return asm_::r(index);
			}

			dxbc::operand_t literal(const float value)
			{
				return asm_::l(value, value, value, value);
			}

			const char* component_name(const std::uint32_t component)
			{
				constexpr std::array names{"xxxx", "yyyy", "zzzz", "wwww"};
				return names.at(component);
			}

			void emit_power(assembler& a, const std::uint32_t value, const float exponent)
			{
				a.log(masked(temp(value), "xyz"), swizzled(temp(value)));
				a.mul(masked(temp(value), "xyz"), swizzled(temp(value)), literal(exponent));
				a.exp(masked(temp(value), "xyz"), swizzled(temp(value)));
			}

			void adapt_model_lighting(assembler& a, const std::uint32_t value) // the shaders use (2 * rgb) ^ 2
			{
				a.sqrt(masked(temp(value), "xyz"), swizzled(temp(value)));
				a.mul(masked(temp(value), "xyz"), swizzled(temp(value)), literal(0.5f));
			}

			void adapt_reflection_probe(assembler& a, const std::uint32_t value)
			{
				switch (current_source_game())
				{
				case source_game::iw3:
					emit_power(a, value, 1.0f / display_gamma);
					break;
				case source_game::iw4:
					a.sqrt(masked(temp(value), "xyz"), swizzled(temp(value)));
					break;
				default: // the shaders use 2 * rgb ^ 2
					a.mul(masked(temp(value), "xyz"), swizzled(temp(value)), literal(0.5f));
					a.sqrt(masked(temp(value), "xyz"), swizzled(temp(value)));
					break;
				}
			}

			void adapt_scene_depth(assembler& a, const std::uint32_t value)
			{
				const auto near_plane = constant_operand(zonetool::iw6::CONST_SRC_CODE_ZNEAR, 0, false);
				a.max(masked(temp(value), "x"), swizzled(temp(value), "xxxx"), literal(std::numeric_limits<float>::min()));
				a.div(masked(temp(value), "xyzw"), swizzled(near_plane, "xxxx"), swizzled(temp(value), "xxxx"));
			}

			void adapt_scene_color(assembler& a, const std::uint32_t value)
			{
				a.max(masked(temp(value), "xyz"), swizzled(temp(value)), literal(0.0f));
				emit_power(a, value, 1.0f / display_gamma);
			}

			void emit_linear_blend_alpha(assembler& a, const std::uint32_t color, const std::uint32_t scratch)
			{
				const auto brightness = masked(temp(scratch), "x");
				a.dp3(brightness, swizzled(temp(color)), literal(1.0f / 3.0f));
				a.add(masked(temp(scratch), "y"), swizzled(temp(scratch), "xxxx"), literal(blend_background));
				a.add(brightness, swizzled(temp(scratch), "xxxx"), literal(-blend_background));
				a.mad(brightness, swizzled(temp(scratch), "xxxx"), swizzled(temp(color), "wwww"), literal(2.0f * blend_background));
				a.div(brightness, swizzled(temp(scratch), "xxxx"), swizzled(temp(scratch), "yyyy"));
				a.mul(masked(temp(color), "w"), swizzled(temp(color), "wwww"), swizzled(temp(scratch), "xxxx"));
			}

			bool has_distance_partition(const MaterialPass& pass)
			{
				const std::span arguments(pass.args.get(), argument_count(pass));
				return current_source_game() == source_game::iw3 && std::ranges::any_of(arguments, [](const MaterialShaderArgument& argument)
				{
					return argument.type == zonetool::iw5::MTL_ARG_CODE_PIXEL_CONST && argument.u.codeConst.index == zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION;
				});
			}

			class pixel_builder
			{
			public:
				pixel_builder(const register_map& registers, const std::set<sm3_to_dxbc::semantic>& vertex_outputs, const pixel_options& options, const bool is_dynamic)
					: registers_(registers)
					, vertex_outputs_(vertex_outputs)
					, options_(options)
					, is_dynamic_(is_dynamic)
				{
				}

				std::string build(const pixel_recipe& recipe, const std::string& name)
				{
					const auto total = this->next_temp_++;
					const auto base = this->emit_pass(*recipe.base, light_type::none, {});
					this->emit([&](assembler& a)
					{
						a.mov(masked(temp(total), "xyzw"), swizzled(temp(base)));
					});

					if (recipe.is_dynamic)
					{
						this->emit_dynamic_lights(recipe, base, total);
					}
					else
					{
						for (auto i = 0u; i < recipe.lights.size(); i++)
						{
							if (recipe.lights[i].pass)
							{
								this->emit_light(recipe.lights[i], {i, false}, base, total);
							}
						}
					}

					this->emit_output(total);

					sm3_to_dxbc::program_layout layout{};
					for (const auto& semantic : this->inputs_)
					{
						layout.inputs.emplace_back(get_semantic_name(semantic.first), semantic.second, get_interpolator(semantic), std::uint8_t{0xF});
					}

					if (this->options_.writes_color)
					{
						layout.outputs.emplace_back("SV_TARGET", 0u, 0u, std::uint8_t{0xF});
					}

					return sm3_to_dxbc::build(alys::shader::pixelshader, layout, std::move(this->code_), this->used_, name);
				}

			private:
				const register_map& registers_;
				const std::set<sm3_to_dxbc::semantic>& vertex_outputs_;
				const pixel_options& options_;
				bool is_dynamic_;
				dxbc::instruction_list code_;
				sm3_to_dxbc::resources used_;
				std::set<sm3_to_dxbc::semantic> inputs_;
				std::uint32_t next_temp_{};

				template <typename Callback>
				void emit(Callback&& callback)
				{
					std::ranges::move(dxbc::assemble(std::forward<Callback>(callback)), std::back_inserter(this->code_));
				}

				dxbc::operand_t input(const sm3_to_dxbc::semantic& semantic)
				{
					this->inputs_.emplace(semantic);
					return asm_::v(get_interpolator(semantic));
				}

				dxbc::operand_t emit_shadow_coords(const light_type type, const light_slot& light)
				{
					const auto coords = this->next_temp_++;
					const auto position = this->next_temp_++;
					const auto world_position = this->input(world_position_semantic);
					const auto matrix = get_light_constant(zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, light);
					this->emit([&](assembler& a)
					{
						a.mov(masked(temp(position), "xyz"), swizzled(world_position, "xyzz"));
						a.mov(masked(temp(position), "w"), literal(1.0f));
						for (auto row = 0u; row < 4; row++)
						{
							constexpr std::array components{"x", "y", "z", "w"};
							a.dp4(masked(temp(coords), components[row]), swizzled(temp(position)), swizzled(constant_operand(matrix, row, light.is_dynamic)));
						}

						if (type == light_type::sun_shadow)
						{
							emit_partition_weight(a, coords, position);
						}
					});

					return temp(coords);
				}

				dxbc::operand_t emit_partitioned_coords()
				{
					const auto coords = this->next_temp_++;
					const auto scratch = this->next_temp_++;
					const auto shadow_coords = this->input(shadow_semantic);
					this->emit([&](assembler& a)
					{
						a.mov(masked(temp(coords), "xyz"), swizzled(shadow_coords, "xyzz"));
						emit_partition_weight(a, coords, scratch);
					});

					return temp(coords);
				}

				static void emit_partition_weight(assembler& a, const std::uint32_t coords, const std::uint32_t scratch) // iw6 cuts the far map (0x14061E5D0)
				{
					const auto scale = constant_operand(zonetool::iw6::CONST_SRC_CODE_SHADOWMAP_SCALE, 0, false);
					a.mad(masked(temp(scratch), "xy"), swizzled(temp(coords), "xyxx"), swizzled(scale, "xyxx"), swizzled(scale, "zzzz"));
					a.max(masked(temp(scratch), "x"), alys::shader::operand_proxy(temp(scratch)).select("xxxx").abs(), alys::shader::operand_proxy(temp(scratch)).select("yyyy").abs());
					a.add(masked(temp(scratch), "y"), literal(8.0f), dxbc::negate(swizzled(temp(scratch), "xxxx")));
					a.lt(masked(temp(scratch), "z"), literal(0.0f), swizzled(temp(scratch), "yyyy"));
					a.min(masked(temp(scratch), "y"), swizzled(temp(scratch), "yyyy"), literal(1.0f));
					a.mad(masked(temp(scratch), "y"), swizzled(temp(scratch), "yyyy"), literal(-0.25f), literal(1.0f));
					a.movc(masked(temp(coords), "w"), swizzled(temp(scratch), "zzzz"), swizzled(temp(scratch), "yyyy"), literal(2.0f));
				}

				std::uint32_t get_material_slot(const std::map<std::uint32_t, std::uint32_t>& slots, const MaterialShaderArgument& argument) const
				{
					return slots.at(argument.u.nameHash);
				}

				sm3_to_dxbc::sampler_binding bind_code_sampler(const std::uint32_t source, const light_slot& light) const
				{
					const auto texture = convert_code_texture(source, light);
					const auto sampler = get_sampler_source(texture);
					sm3_to_dxbc::sampler_binding binding{};
					binding.texture = this->registers_.code_textures.at(texture);
					binding.sampler = this->registers_.code_samplers.at(sampler);
					binding.comparison = sampler == zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SUN;

					switch (texture)
					{
					case zonetool::iw6::TEXTURE_SRC_CODE_MODEL_LIGHTING:
						binding.adapt = adapt_model_lighting;
						break;
					case zonetool::iw6::TEXTURE_SRC_CODE_FLOATZ:
						binding.adapt = adapt_scene_depth;
						break;
					case zonetool::iw6::TEXTURE_SRC_CODE_RESOLVED_POST_SUN:
					case zonetool::iw6::TEXTURE_SRC_CODE_RESOLVED_SCENE:
						if (this->options_.is_gamma_space && !this->options_.keeps_gamma)
						{
							binding.adapt = adapt_scene_color;
						}

						break;
					default:
						break;
					}

					return binding;
				}

				void bind_arguments(sm3_to_dxbc::bindings& bindings, const MaterialPass& pass, const light_slot& light) const
				{
					for (auto i = 0u; i < 3; i++)
					{
						if ((pass.customSamplerFlags >> i) & 1)
						{
							bindings.samplers[static_cast<std::uint16_t>(i + 1)] = {i + 1, i + 1, false, {}};
						}
					}

					if (pass.customSamplerFlags & zonetool::iw6::CUSTOM_SAMPLER_FLAG_USE_REFLECTION_PROBE)
					{
						bindings.samplers[1].adapt = adapt_reflection_probe;
					}

					for (const auto& argument : std::span(pass.args.get(), argument_count(pass)))
					{
						switch (argument.type)
						{
						case zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_CONST:
							bindings.constants[argument.dest] = dxbc::operand_t(asm_::cb(CB_MATERIAL, this->registers_.pixel_rows.at(argument.u.nameHash)));
							break;
						case zonetool::iw5::MTL_ARG_LITERAL_PIXEL_CONST:
						{
							const auto values = *argument.u.literalConst.get();
							bindings.constants[argument.dest] = dxbc::float_row(values[0], values[1], values[2], values[3]);
							break;
						}
						case zonetool::iw5::MTL_ARG_CODE_PIXEL_CONST:
							for (auto row = 0u; row < argument.u.codeConst.rowCount; row++)
							{
								bindings.constants[static_cast<std::uint16_t>(argument.dest + row)] = bind_code_constant(argument, row, light, this->options_.drops_fog);
							}

							break;
						case zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_SAMPLER:
							bindings.samplers[argument.dest] =
							{
								this->get_material_slot(this->registers_.material_textures, argument),
								this->get_material_slot(this->registers_.material_samplers, argument),
								false,
								{},
							};
							break;
						case zonetool::iw5::MTL_ARG_CODE_PIXEL_SAMPLER:
							bindings.samplers[argument.dest] = this->bind_code_sampler(argument.u.codeSampler, light);
							break;
						default:
							break;
						}
					}
				}

				dxbc::operand_t emit_light_specular(const light_slot& light)
				{
					const auto specular = this->next_temp_++;
					const auto scale = this->next_temp_++;
					const auto diffuse = constant_operand(get_light_constant(zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE, light), 0, light.is_dynamic);
					const auto scaled = constant_operand(get_light_constant(zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR, light), 0, light.is_dynamic);
					this->emit([&](assembler& a)
					{
						a.dp3(masked(temp(scale), "x"), swizzled(scaled), literal(1.0f));
						a.dp3(masked(temp(scale), "y"), swizzled(diffuse), literal(1.0f));
						a.add(masked(temp(scale), "xy"), swizzled(temp(scale)), literal(std::numeric_limits<float>::min()));
						a.div(masked(temp(scale), "x"), swizzled(temp(scale), "xxxx"), swizzled(temp(scale), "yyyy")); // r_specularColorScale
						a.add(masked(temp(scale), "y"), dxbc::negate(swizzled(temp(scale), "xxxx")), literal(1.0f));
						a.mul(masked(temp(scale), "y"), swizzled(temp(scale), "yyyy"), literal(srgb_offset / (1.0f + srgb_offset)));
						a.max(masked(temp(specular), "xyz"), swizzled(diffuse), literal(0.0f));
						a.mov(masked(temp(specular), "w"), literal(1.0f));
						emit_power(a, specular, 1.0f / srgb_exponent);
						a.mad(masked(temp(specular), "xyz"), swizzled(temp(specular)), swizzled(temp(scale), "xxxx"), swizzled(temp(scale), "yyyy"));
						a.max(masked(temp(specular), "xyz"), swizzled(temp(specular)), literal(0.0f));
						emit_power(a, specular, srgb_exponent);
					});

					return temp(specular);
				}

				void bind_light_specular(sm3_to_dxbc::bindings& bindings, const MaterialPass& pass, const light_slot& light)
				{
					for (const auto& argument : std::span(pass.args.get(), argument_count(pass)))
					{
						if (argument.type == zonetool::iw5::MTL_ARG_CODE_PIXEL_CONST && argument.u.codeConst.index == zonetool::iw5::CONST_SRC_CODE_LIGHT_SPECULAR)
						{
							bindings.constants[argument.dest] = this->emit_light_specular(light); // iw5 0x663690
						}
					}
				}

				void bind_ambient_lighting(sm3_to_dxbc::bindings& bindings, const MaterialPass& pass)
				{
					for (const auto& argument : std::span(pass.args.get(), argument_count(pass)))
					{
						if (argument.type == zonetool::iw5::MTL_ARG_CODE_PIXEL_SAMPLER && argument.u.codeSampler == zonetool::iw5::TEXTURE_SRC_CODE_MODEL_LIGHTING)
						{
							bindings.samplers[argument.dest].value = this->input(ambient_semantic);
						}
					}
				}

				std::uint32_t emit_pass(const MaterialPass& pass, const light_type type, const light_slot& light)
				{
					const auto shader = pass.pixelShader.get();
					const auto program = d3d9_shader::parse({shader->prog.loadDef.program.get(), shader->prog.loadDef.programSize});

					sm3_to_dxbc::bindings bindings{};
					this->bind_arguments(bindings, pass, light);
					if (current_source_game() != source_game::iw3)
					{
						this->bind_light_specular(bindings, pass, light);
					}

					if (samples_ambient(pass))
					{
						this->bind_ambient_lighting(bindings, pass);
					}

					for (const auto& declaration : program.inputs)
					{
						const sm3_to_dxbc::semantic semantic{declaration.semantic, declaration.semantic_index};
						if (bindings.inputs.contains(semantic))
						{
							continue;
						}

						if (semantic == shadow_semantic && has_distance_partition(pass) && this->vertex_outputs_.contains(semantic))
						{
							bindings.inputs[semantic] = this->emit_partitioned_coords();
							continue;
						}

						const auto is_missing = semantic != position_semantic && !this->vertex_outputs_.contains(semantic);
						const auto has_shadow = type == light_type::sun_shadow || type == light_type::spot_shadow || type == light_type::omni_shadow;
						bindings.inputs[semantic] = is_missing && has_shadow && semantic == shadow_semantic
							? this->emit_shadow_coords(type, light)
							: this->input(semantic);
					}

					const auto color = this->next_temp_++;
					bindings.color = temp(color);
					bindings.first_temp = this->next_temp_;

					auto fragment = sm3_to_dxbc::translate(program, bindings);
					sm3_to_dxbc::merge(this->used_, fragment.used);
					std::ranges::move(fragment.code, std::back_inserter(this->code_));
					this->next_temp_ = fragment.next_temp;
					this->emit_linear_color(color);
					return color;
				}

				void emit_linear_color(const std::uint32_t color)
				{
					if (!this->options_.is_gamma_space || this->options_.keeps_gamma)
					{
						return;
					}

					this->emit([&](assembler& a)
					{
						if (this->options_.is_double_multiply)
						{
							a.max(masked(temp(color), "xyz"), swizzled(temp(color)), literal(0.0f));
							a.mul(masked(temp(color), "xyz"), swizzled(temp(color)), literal(2.0f));
							emit_power(a, color, display_gamma);
							a.mul(masked(temp(color), "xyz"), swizzled(temp(color)), literal(0.5f));
							return;
						}

						a.max(masked(temp(color), "xyz"), swizzled(temp(color)), literal(0.0f));
						a.min(masked(temp(color), "xyz"), swizzled(temp(color)), literal(1.0f));
						if (this->options_.is_gamma_blend)
						{
							emit_linear_blend_alpha(a, color, this->next_temp_++);
						}

						emit_power(a, color, display_gamma);
					});
				}

				void emit_light(const light_pass& light, const light_slot& slot, const std::uint32_t base, const std::uint32_t total)
				{
					const auto color = this->emit_pass(*light.pass, light.type, slot);
					this->emit([&](assembler& a)
					{
						a.add(masked(temp(color), "xyz"), swizzled(temp(color)), dxbc::negate(swizzled(temp(base))));
						a.add(masked(temp(total), "xyz"), swizzled(temp(total)), swizzled(temp(color)));
					});
				}

				template <typename Condition, typename Then, typename Else>
				void emit_branch(Condition&& condition, Then&& then_code, Else&& else_code)
				{
					const auto test = this->next_temp_++;
					this->emit([&](assembler& a)
					{
						condition(a, masked(temp(test), "x"));
						a.if_nz(scalar(temp(test), "x"));
					});

					then_code();
					this->emit([](assembler& a)
					{
						a.else_();
					});

					else_code();
					this->emit([](assembler& a)
					{
						a.endif();
					});
				}

				void emit_dynamic_lights(const pixel_recipe& recipe, const std::uint32_t base, const std::uint32_t total)
				{
					const auto find = [&](const light_type type)
					{
						const auto iter = std::ranges::find(recipe.lights, type, &light_pass::type);
						return iter == recipe.lights.end() ? nullptr : &*iter;
					};

					const auto emit = [&](const light_type type, const light_slot& slot)
					{
						if (const auto light = find(type))
						{
							this->emit_light(*light, slot, base, total);
						}
					};

					const auto shadow_types = constant_operand(zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_SHADOW_TYPES, 0, true);
					const auto types = constant_operand(zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_TYPES, 0, true);
					const auto count = constant_operand(zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_COUNT, 0, true);
					const auto has_sun = find(light_type::sun) || find(light_type::sun_shadow);
					if (has_sun)
					{
						this->emit_branch([&](assembler& a, const dxbc::operand_t& result)
						{
							a.ne(result, swizzled(shadow_types, "xxxx"), literal(0.0f));
						}, [&]
						{
							emit(light_type::sun_shadow, {0, true});
						}, [&]
						{
							emit(light_type::sun, {0, true});
						});
					}

					for (auto i = has_sun ? 1u : 0u; i < 4; i++)
					{
						const light_slot slot{i, true};
						const auto component = component_name(i);
						const auto emit_spot = [&]
						{
							this->emit_branch([&](assembler& a, const dxbc::operand_t& result)
							{
								a.eq(result, swizzled(shadow_types, component), literal(2.0f));
							}, [&]
							{
								emit(light_type::spot_shadow, slot);
							}, [&]
							{
								emit(light_type::spot, slot);
							});
						};

						this->emit_branch([&](assembler& a, const dxbc::operand_t& result)
						{
							a.lt(result, literal(static_cast<float>(i)), swizzled(count, "xxxx"));
						}, [&]
						{
							this->emit_branch([&](assembler& a, const dxbc::operand_t& result)
							{
								a.eq(result, swizzled(types, component), literal(3.0f));
							}, emit_spot, [&]
							{
								emit(light_type::omni, slot);
							});
						}, []
						{
						});
					}
				}

				void emit_alpha_test(assembler& a, const std::uint32_t color)
				{
					const auto test = this->next_temp_++;
					const auto result = masked(temp(test), "x");
					const auto alpha = swizzled(temp(color), "wwww");
					constexpr auto half_alpha = 128.0f / 255.0f;
					switch (this->options_.test)
					{
					case alpha_test::none:
						return;
					case alpha_test::greater_0:
						a.ge(result, literal(0.0f), alpha);
						break;
					case alpha_test::less_128:
						a.ge(result, alpha, literal(half_alpha));
						break;
					case alpha_test::greater_equal_128:
						a.lt(result, alpha, literal(half_alpha));
						break;
					}

					a.discard_nz(scalar(temp(test), "x"));
				}

				void emit_output(const std::uint32_t total)
				{
					this->emit([&](assembler& a)
					{
						this->emit_alpha_test(a, total);
						if (!this->options_.writes_color)
						{
							return;
						}

						a.mov(masked(asm_::o(0), "xyz"), swizzled(temp(total)));
						a.mov(masked(asm_::o(0), "w"), this->options_.is_opaque ? literal(1.0f) : swizzled(temp(total), "wwww"));
					});
				}
			};

			std::string create_null_program()
			{
				return sm3_to_dxbc::build(alys::shader::pixelshader, {}, {}, {}, "null");
			}
		}

		shader_program convert_pixel_shader(const pixel_recipe& recipe, const register_map& registers, const std::set<sm3_to_dxbc::semantic>& vertex_outputs,
			const pixel_options& options, const std::string& name)
		{
			if (!options.writes_color && options.test == alpha_test::none)
			{
				return make_program("null", create_null_program());
			}

			pixel_builder builder(registers, vertex_outputs, options, recipe.is_dynamic);
			return make_program(name.data(), builder.build(recipe, name));
		}
	}
}
