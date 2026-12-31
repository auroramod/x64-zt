#include <std_include.hpp>
#include "techset.hpp"
#include "vertexdecl.hpp"
#include "vertexshader.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			constexpr auto max_name_length = 59u; // iw6_h1 adds 4
			constexpr auto directional_fog_offset = zonetool::iw6::TECHNIQUE_LIT_DFOG - zonetool::iw6::TECHNIQUE_LIT;
			constexpr auto instanced_offset = static_cast<std::uint32_t>(zonetool::iw6::TECHNIQUE_INSTANCED_DEPTH_PREPASS);
			constexpr auto no_displacement_offset = static_cast<std::uint32_t>(zonetool::iw6::TECHNIQUE_NO_DISPLACEMENT_DEPTH_PREPASS);

			const std::vector<slot_source> slot_sources =
			{
				{zonetool::iw5::TECHNIQUE_DEPTH_PREPASS, 0, {zonetool::iw6::TECHNIQUE_DEPTH_PREPASS}, "_zprepass", light_type::none},
				{zonetool::iw5::TECHNIQUE_BUILD_SHADOWMAP_DEPTH, 0, {zonetool::iw6::TECHNIQUE_BUILD_SHADOWMAP_DEPTH}, "_shadow", light_type::none},
				{zonetool::iw5::TECHNIQUE_UNLIT, 0, {zonetool::iw6::TECHNIQUE_UNLIT}, "_unlit", light_type::none},
				{zonetool::iw5::TECHNIQUE_EMISSIVE, zonetool::iw5::TECHNIQUE_EMISSIVE_DFOG, {zonetool::iw6::TECHNIQUE_EMISSIVE}, "_emissive", light_type::none},
				{zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW, zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW_DFOG, {zonetool::iw6::TECHNIQUE_EMISSIVE_SHADOW}, "_emissive_shadow", light_type::none},
				{zonetool::iw5::TECHNIQUE_LIT, zonetool::iw5::TECHNIQUE_LIT_DFOG, {zonetool::iw6::TECHNIQUE_LIT}, "_ln0", light_type::none},
				{zonetool::iw5::TECHNIQUE_LIT_SUN, zonetool::iw5::TECHNIQUE_LIT_SUN_DFOG, {zonetool::iw6::TECHNIQUE_LIT_DIR}, "_ld0", light_type::sun},
				{zonetool::iw5::TECHNIQUE_LIT_SUN_SHADOW, zonetool::iw5::TECHNIQUE_LIT_SUN_SHADOW_DFOG, {zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW}, "_ld1", light_type::sun_shadow},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT, zonetool::iw5::TECHNIQUE_LIT_SPOT_DFOG, {zonetool::iw6::TECHNIQUE_LIT_SPOT}, "_ls0", light_type::spot},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW, zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW_DFOG,
					{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW, zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS}, "_ls1", light_type::spot_shadow},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI, zonetool::iw5::TECHNIQUE_LIT_OMNI_DFOG, {zonetool::iw6::TECHNIQUE_LIT_OMNI}, "_lo0", light_type::omni},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI_SHADOW, zonetool::iw5::TECHNIQUE_LIT_OMNI_SHADOW_DFOG, {zonetool::iw6::TECHNIQUE_LIT_OMNI_SHADOW}, "_lo1", light_type::omni_shadow},
				{zonetool::iw5::TECHNIQUE_LIGHT_SPOT, 0, {zonetool::iw6::TECHNIQUE_LIGHT_SPOT}, "_light_spot", light_type::none},
				{zonetool::iw5::TECHNIQUE_LIGHT_OMNI, 0, {zonetool::iw6::TECHNIQUE_LIGHT_OMNI}, "_light_omni", light_type::none},
				{zonetool::iw5::TECHNIQUE_LIGHT_SPOT_SHADOW, 0,
					{zonetool::iw6::TECHNIQUE_LIGHT_SPOT_SHADOW, zonetool::iw6::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS}, "_light_spot_shadow", light_type::none},
				{zonetool::iw5::TECHNIQUE_FAKELIGHT_NORMAL, 0, {zonetool::iw6::TECHNIQUE_FAKELIGHT_NORMAL}, "_fakelight_normal", light_type::none},
				{zonetool::iw5::TECHNIQUE_FAKELIGHT_VIEW, 0, {zonetool::iw6::TECHNIQUE_FAKELIGHT_VIEW}, "_fakelight_view", light_type::none},
				{zonetool::iw5::TECHNIQUE_SUNLIGHT_PREVIEW, 0, {zonetool::iw6::TECHNIQUE_SUNLIGHT_PREVIEW}, "_sunlight_preview", light_type::none},
				{zonetool::iw5::TECHNIQUE_CASE_TEXTURE, 0, {zonetool::iw6::TECHNIQUE_CASE_TEXTURE}, "_case_texture", light_type::none},
				{zonetool::iw5::TECHNIQUE_WIREFRAME_SOLID, 0, {zonetool::iw6::TECHNIQUE_WIREFRAME_SOLID}, "_wireframe_solid", light_type::none},
				{zonetool::iw5::TECHNIQUE_WIREFRAME_SHADED, 0, {zonetool::iw6::TECHNIQUE_WIREFRAME_SHADED}, "_wireframe_shaded", light_type::none},
				{zonetool::iw5::TECHNIQUE_THERMAL, 0, {zonetool::iw6::TECHNIQUE_THERMAL}, "_thermal", light_type::none},
				{zonetool::iw5::TECHNIQUE_DEBUG_BUMPMAP, 0, {zonetool::iw6::TECHNIQUE_DEBUG_BUMPMAP}, "_debug_bumpmap", light_type::none},
			};

			const std::vector<light_combination> light_combinations =
			{
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SPOT, light_type::sun, light_type::spot},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SPOT_SHADOW, light_type::sun, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SPOT_SHADOW_CUCOLORIS, light_type::sun, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_OMNI, light_type::sun, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_OMNI_SHADOW, light_type::sun, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW_SPOT, light_type::sun_shadow, light_type::spot},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW, light_type::sun_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW_SPOT_SHADOW_CUCOLORIS, light_type::sun_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW_OMNI, light_type::sun_shadow, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_DIR_SHADOW_OMNI_SHADOW, light_type::sun_shadow, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SPOT, light_type::spot, light_type::spot},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SPOT_SHADOW, light_type::spot, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SPOT_SHADOW_CUCOLORIS, light_type::spot, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_OMNI, light_type::spot, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_OMNI_SHADOW, light_type::spot, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_SPOT, light_type::spot_shadow, light_type::spot},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW, light_type::spot_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_SPOT_SHADOW_CUCOLORIS, light_type::spot_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_OMNI, light_type::spot_shadow, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_OMNI_SHADOW, light_type::spot_shadow, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT, light_type::spot_shadow, light_type::spot},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW, light_type::spot_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_SPOT_SHADOW_CUCOLORIS, light_type::spot_shadow, light_type::spot_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI, light_type::spot_shadow, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_OMNI_SHADOW, light_type::spot_shadow, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_OMNI_OMNI, light_type::omni, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_OMNI_OMNI_SHADOW, light_type::omni, light_type::omni_shadow},
				{zonetool::iw6::TECHNIQUE_LIT_OMNI_SHADOW_OMNI, light_type::omni_shadow, light_type::omni},
				{zonetool::iw6::TECHNIQUE_LIT_OMNI_SHADOW_OMNI_SHADOW, light_type::omni_shadow, light_type::omni_shadow},
			};

			std::unordered_set<std::string> dumped_techsets;

			bool is_model_techset(const std::string& name)
			{
				return name.starts_with("m_") || name.starts_with("mc_");
			}

			bool is_world_techset(const std::string& name)
			{
				return name.starts_with("w_") || name.starts_with("wc_");
			}

			std::string get_source_name(const MaterialTechniqueSet* techset)
			{
				std::string name = techset->name.get();
				if (name.starts_with("iw3/"))
				{
					name.erase(0, std::strlen("iw3/"));
				}

				std::ranges::replace(name, '/', '_');
				return name;
			}

			std::string get_target_name(const std::string& source_name, const std::string& suffix)
			{
				if (source_name.size() + suffix.size() <= max_name_length)
				{
					return source_name + suffix;
				}

				const auto hash = utils::cryptography::crc32::compute(reinterpret_cast<const std::uint8_t*>(source_name.data()), source_name.size());
				const auto hash_name = std::format("_{:08x}", hash);
				return source_name.substr(0, max_name_length - suffix.size() - hash_name.size()) + hash_name + suffix;
			}

			const char* get_light_name(const light_type type)
			{
				switch (type)
				{
				case light_type::sun:
					return "d0";
				case light_type::sun_shadow:
					return "d1";
				case light_type::spot:
					return "s0";
				case light_type::spot_shadow:
					return "s1";
				case light_type::omni:
					return "o0";
				case light_type::omni_shadow:
					return "o1";
				default:
					return "n0";
				}
			}

			class techset_converter
			{
			public:
				techset_converter(Material* material, const MaterialTechniqueSet* asset, const std::string& source_name)
					: material_(material)
					, asset_(asset)
					, is_model_(is_model_techset(source_name))
					, is_world_(is_world_techset(source_name))
					, variant_(get_material_variant(material, asset))
					, name_(get_target_name(source_name, get_game_suffix() + get_variant_suffix(this->variant_)))
				{
					this->add_slots();
					if (this->is_model_)
					{
						this->add_light_combinations();
					}

					this->add_registers();
				}

				const std::string& get_name() const
				{
					return this->name_;
				}

				void dump_techset()
				{
					const auto techset = this->allocator_.allocate<zonetool::iw6::MaterialTechniqueSet>();
					techset->name = this->allocator_.duplicate_string(this->name_);
					techset->flags = this->has_displacement_twins() ? 0x4 : 0;

					for (const auto& recipe : this->recipes_)
					{
						const auto technique = this->convert_technique(recipe, false);
						const auto instanced = this->is_model_ ? this->convert_technique(recipe, true) : nullptr;
						for (const auto target : recipe.targets)
						{
							techset->techniques[target] = technique;
							if (instanced)
							{
								techset->techniques[target + instanced_offset] = instanced;
							}

							if (this->has_displacement_twins())
							{
								techset->techniques[target + no_displacement_offset] = technique;
							}
						}
					}

					zonetool::iw6::techset::dump(techset);
				}

				void dump_material(const std::string& material_name)
				{
					dump_states(this->material_, this->name_, material_name, this->variant_, this->get_state_sources());
					this->dump_constant_buffers(material_name);

					zonetool::iw6::Material state{};
					state.stateFlags = convert_state_flags(this->material_);
					zonetool::iw6::techset::dump_stateinfo(this->name_, material_name, &state);
				}

			private:
				Material* material_;
				const MaterialTechniqueSet* asset_;
				bool is_model_;
				bool is_world_;
				material_variant variant_;
				std::string name_;
				std::vector<technique_recipe> recipes_;
				register_map registers_;
				utils::memory::allocator allocator_;
				std::map<std::string, zonetool::iw6::MaterialVertexDeclaration*> vertex_decls_;

				const MaterialTechnique* get_technique(const std::uint32_t slot) const
				{
					return this->asset_->techniques[slot].get();
				}

				bool has_displacement_twins() const
				{
					const auto lit = this->get_technique(zonetool::iw5::TECHNIQUE_LIT);
					return this->is_world_ && lit && (lit->passArray[0].customSamplerFlags
						& (zonetool::iw6::CUSTOM_SAMPLER_FLAG_USE_LIGHTMAP_PRIMARY | zonetool::iw6::CUSTOM_SAMPLER_FLAG_USE_LIGHTMAP_SECONDARY));
				}

				bool drops_fog() const
				{
					return get_pixel_options(this->variant_, slot_group::lit).drops_fog;
				}

				std::uint32_t get_pass_count(const std::uint32_t slot) const
				{
					const auto pass_count = this->get_technique(slot)->passCount;
					return this->drops_fog() ? 1u : pass_count; // the second pass only adds fog
				}

				bool is_same_technique(const std::uint32_t slot, const std::uint32_t other) const
				{
					const auto first = this->get_technique(slot);
					const auto second = this->get_technique(other);
					return first && second && std::string_view(first->name.get()) == second->name.get();
				}

				technique_recipe& get_recipe(const std::string& suffix, const std::uint32_t source)
				{
					const auto iter = std::ranges::find(this->recipes_, suffix, &technique_recipe::suffix);
					if (iter != this->recipes_.end())
					{
						return *iter;
					}

					auto& recipe = this->recipes_.emplace_back();
					recipe.suffix = suffix;
					recipe.source = source;
					return recipe;
				}

				void add_targets(const slot_source& slot, const std::uint32_t source, const bool is_fog_slot)
				{
					const auto is_lit = get_slot_group(source) == slot_group::lit;
					const auto lit_slot = slot.fog_source && source == slot.fog_source ? zonetool::iw5::TECHNIQUE_LIT_DFOG : zonetool::iw5::TECHNIQUE_LIT;
					const auto is_unlit = is_lit && slot.source != zonetool::iw5::TECHNIQUE_LIT && this->is_same_technique(source, lit_slot);
					auto suffix = std::string(is_unlit ? "_ln0" : slot.suffix);
					if (source != slot.source)
					{
						suffix += "_dfog";
					}

					auto& recipe = this->get_recipe(suffix, source);
					for (const auto target : slot.targets)
					{
						recipe.targets.emplace_back(is_fog_slot ? target + (is_lit ? directional_fog_offset : 1) : target);
					}
				}

				void add_slots()
				{
					for (const auto& slot : slot_sources)
					{
						const auto is_unused_prepass = slot.source == zonetool::iw5::TECHNIQUE_DEPTH_PREPASS && this->variant_.region != region_class::opaque;
						if (!this->get_technique(slot.source) || is_unused_prepass)
						{
							continue;
						}

						this->add_targets(slot, slot.source, false);
						if (slot.fog_source)
						{
							const auto has_fog = !this->drops_fog() && this->get_technique(slot.fog_source) && !this->is_same_technique(slot.source, slot.fog_source);
							this->add_targets(slot, has_fog ? slot.fog_source : slot.source, true);
						}
					}
				}

				std::uint32_t find_light_slot(const light_type type, const bool is_fog_slot) const
				{
					const auto iter = std::ranges::find(slot_sources, type, &slot_source::light);
					return is_fog_slot ? iter->fog_source : iter->source;
				}

				void add_light_recipe(const std::string& suffix, const std::vector<light_type>& types, const std::vector<std::uint32_t>& targets, const bool is_dynamic,
					const bool is_fog_slot)
				{
					const auto lit_slot = is_fog_slot ? zonetool::iw5::TECHNIQUE_LIT_DFOG : zonetool::iw5::TECHNIQUE_LIT;
					std::vector<std::pair<light_type, std::uint32_t>> lights;
					auto has_light = false;
					for (const auto type : types)
					{
						const auto slot = this->find_light_slot(type, is_fog_slot);
						if (!this->get_technique(slot))
						{
							return;
						}

						const auto is_lit = !this->is_same_technique(slot, lit_slot);
						lights.emplace_back(is_lit ? type : light_type::none, slot);
						has_light |= is_lit;
					}

					const auto fog_suffix = is_fog_slot ? "_dfog" : "";
					auto& recipe = this->get_recipe((has_light ? suffix : "_ln0") + fog_suffix, lit_slot);
					for (const auto target : targets)
					{
						recipe.targets.emplace_back(is_fog_slot ? target + directional_fog_offset : target);
						if (!is_fog_slot && !this->has_fog_techniques())
						{
							recipe.targets.emplace_back(target + directional_fog_offset);
						}
					}

					if (has_light)
					{
						recipe.lights = lights;
						recipe.is_dynamic = is_dynamic;
					}
				}

				bool has_fog_techniques() const
				{
					return !this->drops_fog() && this->get_technique(zonetool::iw5::TECHNIQUE_LIT_DFOG)
						&& !this->is_same_technique(zonetool::iw5::TECHNIQUE_LIT, zonetool::iw5::TECHNIQUE_LIT_DFOG);
				}

				void add_light_combinations()
				{
					if (!this->get_technique(zonetool::iw5::TECHNIQUE_LIT) || !this->get_technique(zonetool::iw5::TECHNIQUE_LIT_OMNI))
					{
						return;
					}

					for (const auto is_fog_slot : {false, true})
					{
						if (is_fog_slot && !this->has_fog_techniques())
						{
							continue;
						}

						for (const auto& [target, first, second] : light_combinations)
						{
							const auto suffix = std::string("_l") + get_light_name(first) + get_light_name(second);
							this->add_light_recipe(suffix, {first, second}, {target}, false, is_fog_slot);
						}

						this->add_light_recipe("_ldb", {light_type::spot, light_type::spot_shadow, light_type::omni},
							{zonetool::iw6::TECHNIQUE_LIT_DYNAMIC_BRANCHING_CUCOLORIS, zonetool::iw6::TECHNIQUE_LIT_DYNAMIC_BRANCHING}, true, is_fog_slot);
						this->add_light_recipe("_ldb_sun", {light_type::sun, light_type::sun_shadow, light_type::spot, light_type::spot_shadow, light_type::omni},
							{zonetool::iw6::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING_CUCOLORIS, zonetool::iw6::TECHNIQUE_LIT_SUN_DYNAMIC_BRANCHING}, true, is_fog_slot);
					}
				}

				void add_registers()
				{
					auto has_light_pairs = false;
					for (const auto& recipe : this->recipes_)
					{
						const auto technique = this->get_technique(recipe.source);
						for (auto i = 0u; i < this->get_pass_count(recipe.source); i++)
						{
							add_pass_registers(this->registers_, technique->passArray[i]);
						}

						has_light_pairs |= !recipe.lights.empty();
					}

					assign_registers(this->registers_, has_light_pairs);
				}

				std::optional<light_slot> find_sun(const technique_recipe& recipe) const
				{
					const auto is_sun = [](const light_type type)
					{
						return type == light_type::sun || type == light_type::sun_shadow;
					};

					const auto has_sun = recipe.lights.empty()
						? std::ranges::any_of(slot_sources, [&](const slot_source& slot)
							{
								return is_sun(slot.light) && (slot.source == recipe.source || slot.fog_source == recipe.source);
							})
						: is_sun(recipe.lights.front().first);
					return has_sun ? std::optional(light_slot{0, recipe.is_dynamic}) : std::nullopt;
				}

				const MaterialPass* get_vertex_pass(const technique_recipe& recipe, const std::uint32_t pass) const
				{
					if (recipe.lights.empty())
					{
						return &this->get_technique(recipe.source)->passArray[pass];
					}

					const auto sun_pass = &this->get_technique(recipe.lights.front().second)->passArray[0];
					if (this->find_sun(recipe) && uses_ambient(*sun_pass))
					{
						return sun_pass; // the omni shader has no sun weight
					}

					const auto is_fog_slot = recipe.source == zonetool::iw5::TECHNIQUE_LIT_DFOG;
					return &this->get_technique(is_fog_slot ? zonetool::iw5::TECHNIQUE_LIT_OMNI_DFOG : zonetool::iw5::TECHNIQUE_LIT_OMNI)->passArray[0];
				}

				pixel_recipe create_pixel_recipe(const technique_recipe& recipe, const std::uint32_t pass) const
				{
					pixel_recipe result{};
					result.base = &this->get_technique(recipe.source)->passArray[pass];
					result.is_dynamic = recipe.is_dynamic;
					for (const auto& [type, slot] : recipe.lights)
					{
						if (type != light_type::none || !recipe.is_dynamic)
						{
							result.lights.emplace_back(type != light_type::none ? &this->get_technique(slot)->passArray[0] : nullptr, type);
						}
					}

					return result;
				}

				template <typename T>
				T* convert_shader(const shader_program& program)
				{
					const auto shader = this->allocator_.allocate<T>();
					shader->name = this->allocator_.duplicate_string(program.name);
					shader->prog.loadDef.program = this->allocator_.allocate_array<unsigned char>(program.code.size());
					std::memcpy(shader->prog.loadDef.program, program.code.data(), program.code.size());
					shader->prog.loadDef.programSize = static_cast<unsigned int>(program.code.size());
					shader->prog.loadDef.microCodeCrc = utils::cryptography::crc32::compute(shader->prog.loadDef.program, program.code.size());
					return shader;
				}

				void convert_arguments(zonetool::iw6::MaterialPass& new_pass, const pass_arguments& arguments, const bool is_instanced)
				{
					auto all_arguments = arguments.per_prim;
					if (is_instanced)
					{
						all_arguments.clear();
					}

					new_pass.perPrimArgCount = static_cast<unsigned char>(all_arguments.size());
					new_pass.perObjArgCount = static_cast<unsigned char>(arguments.per_object.size());
					new_pass.stableArgCount = static_cast<unsigned char>(arguments.stable.size());
					new_pass.perPrimArgSize = static_cast<unsigned short>(is_instanced ? 0 : arguments.buffer_sizes[CB_PER_PRIM]);
					new_pass.perObjArgSize = static_cast<unsigned short>(arguments.buffer_sizes[CB_PER_OBJECT]);
					new_pass.stableArgSize = static_cast<unsigned short>(arguments.buffer_sizes[CB_STABLE]);

					all_arguments.insert(all_arguments.end(), arguments.per_object.begin(), arguments.per_object.end());
					all_arguments.insert(all_arguments.end(), arguments.stable.begin(), arguments.stable.end());
					new_pass.args = this->allocator_.allocate_array<zonetool::iw6::MaterialShaderArgument>(all_arguments.size());
					std::ranges::copy(all_arguments, new_pass.args);
				}

				std::uint32_t get_buffer_flags(const zonetool::iw6::MaterialPass& pass, const pass_arguments& arguments, const bool is_instanced) const
				{
					auto flags = 0u;
					flags |= pass.perPrimArgSize ? zonetool::iw6::CUSTOM_BUFFER_PER_PRIM : 0;
					flags |= pass.perObjArgSize ? zonetool::iw6::CUSTOM_BUFFER_PER_OBJECT : 0;
					flags |= pass.stableArgSize ? zonetool::iw6::CUSTOM_BUFFER_PER_STABLE : 0;
					flags |= arguments.has_material_constants ? zonetool::iw6::CUSTOM_BUFFER_MATERIAL : 0;
					if (is_instanced)
					{
						flags |= 0x200; // cb6
						flags |= pass.precompiledIndex == zonetool::iw6::PRECOMPILED_INDEX_LIT ? 0x400 : 0; // cb7
						flags |= pass.precompiledIndex == zonetool::iw6::PRECOMPILED_INDEX_AMBIENT ? 0x800 : 0;
					}

					return flags;
				}

				zonetool::iw6::MaterialVertexDeclaration* convert_decl(const MaterialPass& pass, const vertex_program& vertex)
				{
					const auto decl = convert_vertex_decl(pass.vertexDecl.get(), vertex.inputs, this->is_world_, this->allocator_);
					return this->vertex_decls_.try_emplace(decl->name, decl).first->second;
				}

				bool convert_pass(const technique_recipe& recipe, const std::uint32_t pass_index, zonetool::iw6::MaterialPass& new_pass, const bool is_instanced)
				{
					const auto& vertex_pass = *this->get_vertex_pass(recipe, pass_index);
					const auto options = get_pixel_options(this->variant_, get_slot_group(recipe.source));
					const auto sun = this->find_sun(recipe);
					const vertex_options vertex_settings{options.drops_fog, this->is_model_, is_instanced, sun};

					const auto vertex = convert_vertex_shader(vertex_pass, this->registers_, {options.drops_fog, this->is_model_, false, sun});
					if (is_instanced && !can_instance(vertex))
					{
						return false;
					}

					const auto pixel_name = recipe.lights.empty()
						? this->get_technique(recipe.source)->passArray[pass_index].pixelShader->name.get()
						: this->get_technique(recipe.lights.front().second)->passArray[0].pixelShader->name.get() + recipe.suffix;
					const auto pixel = convert_pixel_shader(this->create_pixel_recipe(recipe, pass_index), this->registers_, vertex.outputs, options, pixel_name);
					const auto arguments = create_arguments(this->registers_, vertex, pixel, recipe.is_dynamic);
					const auto used_vertex = is_instanced ? convert_vertex_shader(vertex_pass, this->registers_, vertex_settings) : vertex;

					auto vertex_object = alys::shader::shader_object::parse(used_vertex.code);
					auto pixel_object = alys::shader::shader_object::parse(pixel.code);
					dxbc::check_linkage(vertex_object, pixel_object, pixel.name);

					new_pass.vertexShader = this->convert_shader<zonetool::iw6::MaterialVertexShader>(used_vertex);
					new_pass.pixelShader = this->convert_shader<zonetool::iw6::MaterialPixelShader>(pixel);
					new_pass.vertexDecl = this->convert_decl(vertex_pass, vertex);
					new_pass.pixelOutputMask = options.writes_color ? 1 : 0;
					new_pass.customSamplerFlags = arguments.custom_sampler_flags;
					new_pass.precompiledIndex = get_precompiled_index(vertex, pixel);
					this->convert_arguments(new_pass, arguments, is_instanced);
					new_pass.customBufferFlags = this->get_buffer_flags(new_pass, arguments, is_instanced);

					zonetool::iw6::vertex_shader::dump(new_pass.vertexShader);
					zonetool::iw6::pixel_shader::dump(new_pass.pixelShader);
					return true;
				}

				static bool reads_spot_light(const zonetool::iw6::MaterialPass& pass)
				{
					const std::span arguments(pass.args, pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount);
					return std::ranges::any_of(arguments, [](const zonetool::iw6::MaterialShaderArgument& argument)
					{
						const auto index = argument.u.codeConst.index;
						return argument.type == zonetool::iw6::MTL_ARG_CODE_CONST
							&& (index == zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR || index == zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS
								|| index == zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR1 || index == zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS1);
					});
				}

				zonetool::iw6::MaterialTechnique* convert_technique(const technique_recipe& recipe, const bool is_instanced)
				{
					const auto source = this->get_technique(recipe.source);
					const auto pass_count = this->get_pass_count(recipe.source);
					const auto size = sizeof(zonetool::iw6::MaterialTechniqueHeader) + sizeof(zonetool::iw6::MaterialPass) * pass_count;
					const auto technique = this->allocator_.manual_allocate<zonetool::iw6::MaterialTechnique>(size);
					technique->hdr.name = this->allocator_.duplicate_string((is_instanced ? "instanced_" : "") + this->name_ + recipe.suffix);
					technique->hdr.passCount = static_cast<unsigned short>(pass_count);
					technique->hdr.flags = source->flags & (zonetool::iw6::MTL_TECHFLAG_NEEDS_RESOLVED_POST_SUN | zonetool::iw6::MTL_TECHFLAG_NEEDS_RESOLVED_SCENE
						| zonetool::iw6::MTL_TECHFLAG_DEFAULT_DEPTH);

					for (auto i = 0u; i < pass_count; i++)
					{
						if (!this->convert_pass(recipe, i, technique->passArray[i], is_instanced))
						{
							return nullptr;
						}

						if (reads_spot_light(technique->passArray[i]))
						{
							technique->hdr.flags |= zonetool::iw6::MTL_TECHFLAG_SPOT_LIGHT;
						}
					}

					return technique;
				}

				std::map<std::uint32_t, state_source> get_state_sources() const
				{
					std::map<std::uint32_t, state_source> sources;
					for (const auto& recipe : this->recipes_)
					{
						const state_source source{recipe.source, this->get_pass_count(recipe.source), get_slot_group(recipe.source)};
						for (const auto target : recipe.targets)
						{
							sources[target] = source;
							if (this->is_model_)
							{
								sources[target + instanced_offset] = source;
							}

							if (this->has_displacement_twins())
							{
								sources[target + no_displacement_offset] = source;
							}
						}
					}

					return sources;
				}

				void fill_constant_buffer(const std::map<std::uint32_t, std::uint32_t>& rows, unsigned char*& data, unsigned int& data_size, unsigned short*& offsets,
					unsigned int& offset_count, const std::string& material_name)
				{
					if (rows.empty())
					{
						return;
					}

					data_size = static_cast<unsigned int>(rows.size() * sizeof(float[4]));
					data = this->allocator_.allocate_array<unsigned char>(data_size);
					offset_count = this->material_->constantCount;
					offsets = this->allocator_.allocate_array<unsigned short>(offset_count);
					std::fill_n(offsets, offset_count, std::uint16_t{0xFFFF});

					for (const auto& [hash, row] : rows)
					{
						const std::span constants(this->material_->constantTable.get(), this->material_->constantCount);
						const auto constant = std::ranges::find(constants, hash, &MaterialConstantDef::nameHash);
						if (constant == constants.end())
						{
							ZONETOOL_WARNING("material \"%s\" has no value for shader constant 0x%X", material_name.data(), hash);
							continue;
						}

						const auto offset = row * sizeof(float[4]);
						std::memcpy(data + offset, constant->literal, sizeof(float[4]));
						offsets[constant - constants.begin()] = static_cast<unsigned short>(offset);
					}
				}

				void dump_constant_buffers(const std::string& material_name)
				{
					std::array<std::uint8_t, zonetool::iw6::TECHNIQUE_COUNT> indexes{};
					indexes.fill(0xFF);

					const auto has_constants = !this->registers_.vertex_rows.empty() || !this->registers_.pixel_rows.empty();
					zonetool::iw6::MaterialConstantBufferDef def{};
					if (has_constants)
					{
						this->fill_constant_buffer(this->registers_.vertex_rows, def.vsData, def.vsDataSize, def.vsOffsetData, def.vsOffsetDataSize, material_name);
						this->fill_constant_buffer(this->registers_.pixel_rows, def.psData, def.psDataSize, def.psOffsetData, def.psOffsetDataSize, material_name);
						for (const auto& [target, source] : this->get_state_sources())
						{
							indexes[target] = 0;
						}
					}

					zonetool::iw6::techset::dump_constant_buffer_indexes(this->name_, material_name, indexes.data());
					zonetool::iw6::techset::dump_constant_buffer_def_array(this->name_, material_name, has_constants ? 1 : 0, &def);
				}
			};
		}

		std::string dump(Material* material, const std::string& material_name)
		{
			const auto techset = material->techniqueSet.get();
			const auto source = techset->remappedTechniqueSet ? techset->remappedTechniqueSet.get() : techset;

			techset_converter converter(material, source, get_source_name(techset));
			if (dumped_techsets.emplace(filesystem::get_dump_path() + converter.get_name()).second)
			{
				converter.dump_techset();
			}

			converter.dump_material(material_name);
			return converter.get_name();
		}
	}
}
