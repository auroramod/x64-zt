#include <std_include.hpp>
#include "script_translator.hpp"
#include "level_script.hpp"
#include "assets/particle_system.hpp"
#include "assets/sound.hpp"

#include <formats/scripts/script_tree.hpp>
#include <utils/string.hpp>

namespace zonetool::convert::h1_iw7::script_translator
{
	namespace
	{
		namespace gsc = xsk::gsc;
		namespace source = zonetool::h1;
		namespace target = zonetool::h1::converter::iw7;
		using namespace script_tree;

		const std::vector<counterpart> counterparts
		{
			{"common_scripts/utility", "scripts/engine/utility", {"array_add", "array_call", "array_combine", "array_randomize", "array_remove", "array_removeundefined",
				"array_sort_with_func", "array_thread", "cointoss", "delaycall", "exploder", "flag", "flag_clear", "flag_exist", "flag_init", "flag_set", "flag_wait",
				"flag_waitopen", "get_links", "getfx", "getstruct", "getstructarray", "issp", "noself_delaycall", "noself_func", "play_loop_sound_on_entity",
				"play_loopsound_in_space", "play_sound_in_space", "random", "randomvector", "self_func", "spawn_tag_origin", "ter_op", "trigger_off", "trigger_on",
				"waitframe", "waittill_any", "waittill_any_ents", "waittill_any_in_array_or_timeout", "waittill_any_return", "waittill_any_timeout_no_endon_death", "waittill_either",
				"waittill_notify_or_timeout"}},
			{"maps/mp/_movers", "scripts/mp/movers", {"mover_suicide", "notify_moving_platform_invalid", "player_pushed_kill",
				"script_mover_add_parameters", "script_mover_is_script_mover", "stop_player_pushed_kill", "unresolved_collision_owner_damage",
				"unresolved_collision_void"}},
			{"maps/mp/_utility", "scripts/mp/utility", {"gameflagwait", "getlinknamenodes", "getminutespassed", "getotherteam", "getwatcheddvar",
				"isenemy", "isjuggernaut", "ismlgmatch", "isreallyalive", "isstrstart", "isusingremote", "levelflag", "levelflagclear", "levelflagset",
				"playplayerandnpcsounds", "playsoundonplayers"}},
			{"maps/mp/agents/_agent_utility", "scripts/mp/agents/agent_utility", {"getactiveagentsoftype"}},
		};

		const std::vector<material_argument> material_arguments
		{
			{"objective_add", 3},
			{"objective_icon", 1},
			{"precacheshader", 0},
			{"setshader", 0},
		};

		gsc::iw7::context& script_context()
		{
			static auto context = []
			{
				auto result = std::make_unique<gsc::iw7::context>(gsc::instance::server);
				result->init(gsc::build::prod, {});
				return result;
			}();
			return *context;
		}

		gsc::program::ptr parse(const std::string& path, const std::string& text)
		{
			return script_context().parser().parse_source(path + ".gsc", std::vector<std::uint8_t>{text.begin(), text.end()});
		}

		std::string print(const gsc::program& tree)
		{
			const auto text = script_context().printer().print(tree);
			return {text.begin(), text.end()};
		}

		bool is_empty(gsc::stmt& statement)
		{
			const auto are_empty = [](gsc::stmt_list& list)
			{
				return std::ranges::all_of(list.list, [](const auto& entry) { return !entry || is_empty(*entry); });
			};

			switch (statement.kind())
			{
			case gsc::node::stmt_empty:
				return true;
			case gsc::node::stmt_list:
				return are_empty(statement.as<gsc::stmt_list>());
			case gsc::node::stmt_comp:
				return are_empty(*statement.as<gsc::stmt_comp>().block);
			case gsc::node::stmt_if:
				return is_empty(*statement.as<gsc::stmt_if>().body);
			case gsc::node::stmt_ifelse:
				return is_empty(*statement.as<gsc::stmt_ifelse>().stmt_if) && is_empty(*statement.as<gsc::stmt_ifelse>().stmt_else);
			default:
				return false;
			}
		}

		gsc::expr::ptr make_number(const gsc::location& location, const float value)
		{
			return gsc::expr_float::make(location, std::format("{:.5f}", value));
		}

		gsc::expr::ptr answer_animation_query(gsc::expr& value) // the target has no animtree
		{
			if (!value.is<gsc::expr_call>())
			{
				return nullptr;
			}

			auto& function = *value.as<gsc::expr_call>().value;
			const auto is_length = calls(function, "getanimlength");
			if (!is_length && !calls(function, "getnotetracktimes"))
			{
				return nullptr;
			}

			const auto& arguments = function.as<gsc::expr_function>().args->list;
			if (arguments.empty() || !arguments[0]->is<gsc::expr_animation>())
			{
				return nullptr;
			}

			const auto* animation = source::db_find_x_asset_header_safe(source::ASSET_TYPE_XANIMPARTS, arguments[0]->as<gsc::expr_animation>().value).parts;
			if (!animation)
			{
				return nullptr;
			}

			if (is_length)
			{
				return make_number(value.loc(), animation->numframes / animation->framerate);
			}

			const auto* note = literal_argument(function, 1);
			if (!note)
			{
				return nullptr;
			}

			auto times = gsc::expr_arguments::make(value.loc());
			for (const auto& entry : std::span(animation->notify, animation->notifyCount))
			{
				if (*note == zonetool::SL_ConvertToString(entry.name))
				{
					times->list.push_back(make_number(value.loc(), entry.time));
				}
			}

			if (times->list.empty())
			{
				return gsc::expr_empty_array::make(value.loc());
			}

			return gsc::expr_add_array::make(value.loc(), std::move(times));
		}

		bool sets_renderer_dvar(gsc::stmt& statement)
		{
			if (!statement.is<gsc::stmt_expr>() || !statement.as<gsc::stmt_expr>().value->is<gsc::expr_call>())
			{
				return false;
			}

			auto& function = *statement.as<gsc::stmt_expr>().value->as<gsc::expr_call>().value;
			const auto* dvar = literal_argument(function, 0);
			if (!dvar || (!dvar->starts_with("r_") && !dvar->starts_with("sm_")))
			{
				return false;
			}

			const std::string_view name = function.as<gsc::expr_function>().name->value;
			return name == "setdvar" || name == "setdvar_cg_ng" || name == "setdynamicdvar" || name == "setsaveddvar";
		}

		bool sets_game_state(gsc::stmt& statement)
		{
			if (!statement.is<gsc::stmt_expr>() || !statement.as<gsc::stmt_expr>().value->is<gsc::expr_assign>())
			{
				return false;
			}

			auto& destination = *statement.as<gsc::stmt_expr>().value->as<gsc::expr_assign>().lvalue;
			return destination.is<gsc::expr_array>() && destination.as<gsc::expr_array>().obj->is<gsc::expr_game>();
		}

		bool sets_callback(gsc::stmt& statement)
		{
			return statement.is<gsc::stmt_expr>() && statement.as<gsc::stmt_expr>().value->is<gsc::expr_assign>()
				&& statement.as<gsc::stmt_expr>().value->as<gsc::expr_assign>().rvalue->is<gsc::expr_reference>();
		}

		bool is_effect_load(gsc::expr& value)
		{
			return value.is<gsc::expr_call>() && calls(*value.as<gsc::expr_call>().value, "loadfx");
		}

		bool stores_effect(gsc::stmt& statement)
		{
			return statement.is<gsc::stmt_expr>() && statement.as<gsc::stmt_expr>().value->is<gsc::expr_assign>()
				&& is_effect_load(*statement.as<gsc::stmt_expr>().value->as<gsc::expr_assign>().rvalue);
		}

		source::FxEffectDef* find_effect(const std::string& name)
		{
			auto* effect = source::db_find_x_asset_header_safe(source::ASSET_TYPE_FX, name).fx;
			return effect ? effect : source::db_find_x_asset_header_safe(source::ASSET_TYPE_FX, utils::string::to_lower(name)).fx;
		}

		void convert_effect_name(std::string& name)
		{
			auto* effect = find_effect(name);
			target::particle_system::dump(effect);
			name = target::particle_system::asset_name(effect->name);
		}

		void inline_arguments(source_script& script)
		{
			std::map<std::string, std::vector<gsc::expr_function*>> uses;
			std::set<std::string> assigned;
			for (const auto& entry : script.functions)
			{
				visit_statements(*entry.second->body->block, [&](gsc::stmt::ptr& statement)
				{
					visit_expressions(*statement, [&](gsc::expr::ptr& value)
					{
						if (value->is<gsc::expr_call>() && value->as<gsc::expr_call>().value->is<gsc::expr_function>())
						{
							auto& function = value->as<gsc::expr_call>().value->as<gsc::expr_function>();
							uses[function.name->value].push_back(&function);
						}
						else if (value->is<gsc::expr_assign>() && value->as<gsc::expr_assign>().lvalue->is<gsc::expr_identifier>())
						{
							assigned.insert(entry.first + "/" + value->as<gsc::expr_assign>().lvalue->as<gsc::expr_identifier>().value);
						}
					});
					return true;
				});
			}

			for (const auto& [name, function] : script.functions)
			{
				const auto use = uses.find(name);
				if (use == uses.end() || use->second.size() != 1 || !use->second.front()->path->value.empty())
				{
					continue;
				}

				std::map<std::string, std::string> values;
				const auto& parameters = function->params->list;
				for (auto i = 0u; i < parameters.size(); i++)
				{
					const auto* value = literal_argument(*use->second.front(), i);
					if (value && !assigned.contains(name + "/" + parameters[i]->value))
					{
						values.emplace(parameters[i]->value, *value);
					}
				}

				visit_statements(*function->body->block, [&](gsc::stmt::ptr& statement)
				{
					visit_expressions(*statement, [&](gsc::expr::ptr& value)
					{
						if (value->is<gsc::expr_identifier>() && values.contains(value->as<gsc::expr_identifier>().value))
						{
							value = gsc::expr_string::make(value->loc(), values.at(value->as<gsc::expr_identifier>().value));
						}
						else if (value->is<gsc::expr_binary>())
						{
							const auto& binary = value->as<gsc::expr_binary>();
							if (binary.oper == gsc::expr_binary::op::add && binary.lvalue->is<gsc::expr_string>() && binary.rvalue->is<gsc::expr_string>())
							{
								value = gsc::expr_string::make(value->loc(), binary.lvalue->as<gsc::expr_string>().value + binary.rvalue->as<gsc::expr_string>().value);
							}
						}
					});
					return true;
				});
			}
		}

		std::string target_identifier(const std::string& name)
		{
			return name.starts_with("_id_") ? "zt_" + utils::string::to_lower(name.substr(4)) : name;
		}

		class linker
		{
		public:
			explicit linker(const std::string& map)
				: prefix_("maps/mp/" + map), root_{this->prefix_, "main"}, precache_{this->prefix_ + "_precache", "main"}, generated_{this->prefix_ + "_fx",
					std::format("maps/createart/{}_art", map), "maps/mp/_compass", "maps/mp/_load"}
			{
			}

			translation run()
			{
				translation result{.untranslated = this->read_script(this->prefix_)};
				if (!this->has_function(this->root_))
				{
					return result;
				}

				while (this->drop_unusable_functions())
				{
				}

				const auto names = this->reachable_functions();
				for (const auto& name : names)
				{
					this->rewrite(name, result);
				}

				const auto kept = this->prune_root();
				result.untranslated = this->find_untranslated(result.untranslated, names, kept);
				if (kept.empty())
				{
					return result;
				}

				const auto tree = gsc::program::make();
				for (const auto& name : names)
				{
					this->move_function(name, *tree);
				}

				result.source = print(*tree);
				ZONETOOL_INFO("map script \"%s\": translated %zu functions", this->prefix_.data(), names.size());
				return result;
			}

		private:
			std::string read_script(const std::string& path) const
			{
				auto text = level_script::read(path + ".gsc");
				if (path == this->prefix_ && level_script::read(this->precache_.path + ".gsc").contains("add_destructible_type_function"))
				{
					const std::string load = "maps\\mp\\_load::main();";
					if (const auto position = text.find(load); position != std::string::npos)
					{
						text.insert(position + load.size(), "\n    thread common_scripts\\_destructible::init();"); // _load starts it
					}
				}

				return text;
			}

			source_script* find_script(const std::string& path)
			{
				const auto [entry, inserted] = this->scripts_.try_emplace(path);
				auto& script = entry->second;
				if (!inserted || (!path.starts_with(this->prefix_) && !level_script::is_shared(path)))
				{
					return script.tree ? &script : nullptr;
				}

				const auto text = this->read_script(path);
				if (text.empty())
				{
					return nullptr;
				}

				try
				{
					script.tree = parse(path, text);
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("script \"%s\" does not parse: %s", path.data(), e.what());
					return nullptr;
				}

				for (auto& declaration : script.tree->declarations)
				{
					if (declaration->is<gsc::decl_function>())
					{
						auto& function = declaration->as<gsc::decl_function>();
						script.functions.emplace(function.name->value, &function);
						visit_statements(*function.body->block, [](gsc::stmt::ptr& statement)
						{
							visit_expressions(*statement, [](gsc::expr::ptr& value)
							{
								if (auto answer = answer_animation_query(*value))
								{
									value = std::move(answer);
								}
							});
							return true;
						});
					}
				}

				if (path.starts_with("destructible_scripts/"))
				{
					inline_arguments(script);
				}

				return &script;
			}

			bool has_function(const function_name& name)
			{
				const auto* script = this->find_script(name.path);
				return script && script->functions.contains(name.name);
			}

			gsc::stmt_list& body_of(const function_name& name)
			{
				return *this->find_script(name.path)->functions.at(name.name)->body->block;
			}

			link resolve(const std::string& script, const std::string& path, const std::string& name, const bool is_method)
			{
				const function_name wanted{path.empty() ? script : path, name};
				if (path.empty() && !this->has_function(wanted))
				{
					if (name == "activateclientexploder")
					{
						return {link_kind::counterpart, {"scripts/engine/utility", "exploder"}};
					}

					if (name == "waitframe")
					{
						return {link_kind::counterpart, {"scripts/engine/utility", name}};
					}

					const auto named = !name.starts_with("_func_") && !name.starts_with("_meth_");
					const auto exists = is_method ? script_context().meth_exists(name) : script_context().func_exists(name);
					return {named && exists ? link_kind::builtin : link_kind::missing, {"", name}};
				}

				if (this->generated_.contains(wanted.path))
				{
					return {link_kind::generated, wanted};
				}

				for (const auto& entry : counterparts)
				{
					if (wanted.path == entry.source && std::ranges::find(entry.functions, wanted.name) != entry.functions.end())
					{
						return {link_kind::counterpart, {std::string(entry.target), wanted.name}};
					}
				}

				if (wanted.path == "common_scripts/utility" && wanted.name != "add_destructible_type_function")
				{
					return {link_kind::missing, wanted};
				}

				return {this->has_function(wanted) && !this->unusable_.contains(wanted) ? link_kind::translated : link_kind::missing, wanted};
			}

			template <typename F>
			void for_each_link(const std::string& script, gsc::stmt& statement, const F& callback)
			{
				visit_expressions(statement, [&](gsc::expr::ptr& value)
				{
					if (value->is<gsc::expr_call>() || value->is<gsc::expr_method>())
					{
						const auto is_method = value->is<gsc::expr_method>();
						auto& call = is_method ? *value->as<gsc::expr_method>().value : *value->as<gsc::expr_call>().value;
						if (call.is<gsc::expr_function>())
						{
							auto& function = call.as<gsc::expr_function>();
							callback(this->resolve(script, function.path->value, function.name->value, is_method), *function.path, *function.name);
						}
					}
					else if (value->is<gsc::expr_reference>())
					{
						auto& reference = value->as<gsc::expr_reference>();
						auto resolved = this->resolve(script, reference.path->value, reference.name->value, false);
						if (resolved.kind == link_kind::missing && reference.path->value.empty())
						{
							resolved = this->resolve(script, reference.path->value, reference.name->value, true);
						}

						callback(resolved, *reference.path, *reference.name);
					}
				});
			}

			verdict judge(const function_name& owner, gsc::stmt& statement, std::string* reason = nullptr)
			{
				const auto is_root = owner == this->root_;
				if (sets_renderer_dvar(statement) || (is_root && sets_game_state(statement)))
				{
					return verdict::drop;
				}

				auto is_generated = false;
				std::string missing;
				this->for_each_link(owner.path, statement, [&](const link& resolved, const auto&, const auto&)
				{
					is_generated |= resolved.kind == link_kind::generated;
					if (resolved.kind == link_kind::missing)
					{
						missing = resolved.target.path.empty() ? resolved.target.name : resolved.target.path + "::" + resolved.target.name;
					}
				});

				visit_expressions(statement, [&](gsc::expr::ptr& value)
				{
					if (value->is<gsc::expr_animtree>() || value->is<gsc::expr_animation>())
					{
						missing = "an animtree";
					}
					else if (is_effect_load(*value))
					{
						const auto* name = literal_argument(*value->as<gsc::expr_call>().value, 0);
						if (name ? !find_effect(*name) : owner.path != "common_scripts/_destructible")
						{
							missing = name ? *name : "an effect name from a variable";
						}
					}
				});

				if (missing.empty() && is_root && sets_callback(statement))
				{
					missing = "a callback of the source game";
				}

				if (missing.empty())
				{
					return is_generated ? verdict::drop : verdict::keep;
				}

				if (reason)
				{
					*reason = missing;
				}

				const auto is_list = owner == this->precache_ || level_script::is_animated_model(owner.path);
				const auto is_unused_kind = level_script::is_shared(owner.path) && stores_effect(statement); // not in the map zone
				return is_root || is_list || is_unused_kind ? verdict::drop : verdict::fail;
			}

			std::set<function_name> reachable_functions()
			{
				std::set<function_name> result{this->root_};
				std::vector<function_name> pending{this->root_};
				while (!pending.empty())
				{
					const auto current = pending.back();
					pending.pop_back();
					visit_statements(this->body_of(current), [&](gsc::stmt::ptr& statement)
					{
						if (this->judge(current, *statement) != verdict::keep)
						{
							return false;
						}

						this->for_each_link(current.path, *statement, [&](const link& resolved, const auto&, const auto&)
						{
							if (resolved.kind == link_kind::translated && result.insert(resolved.target).second)
							{
								pending.push_back(resolved.target);
							}
						});
						return true;
					});
				}

				return result;
			}

			bool drop_unusable_functions()
			{
				const auto known = this->unusable_.size();
				for (const auto& name : this->reachable_functions())
				{
					std::string reason;
					auto usable = true;
					visit_statements(this->body_of(name), [&](gsc::stmt::ptr& statement)
					{
						usable = usable && this->judge(name, *statement, &reason) != verdict::fail;
						return usable;
					});

					if (!usable)
					{
						ZONETOOL_WARNING("script \"%s\": %s needs %s, IW7 has no counterpart, so its calls are left out", name.path.data(), name.name.data(),
							reason.data());
						this->unusable_.insert(name);
					}
				}

				return this->unusable_.size() != known;
			}

			std::string target_name(const function_name& name) const
			{
				if (name == this->root_)
				{
					return "zt_map_main";
				}

				const auto file = name.path.substr(name.path.rfind('/') + 1);
				const auto start = level_script::is_shared(name.path) ? file.find_first_not_of('_') : this->prefix_.size() - name.path.rfind('/');
				const auto script = name.path == this->prefix_ ? "" : file.substr(start) + "_";
				const auto text = script + target_identifier(name.name);
				return script_context().func_exists(text) || script_context().meth_exists(text) ? text + "_h1" : text;
			}

			static void find_asset(const std::string& name, translation& result)
			{
				if (name == "tag_origin" || name.find('_') == std::string::npos)
				{
					return;
				}

				if (source::db_find_x_asset_header_safe(source::ASSET_TYPE_XANIMPARTS, name).data)
				{
					result.animations.insert(name);
				}
				else if (source::db_find_x_asset_header_safe(source::ASSET_TYPE_XMODEL, name).data)
				{
					result.models.insert(name);
				}
				else if (target::sound::find(name))
				{
					result.sounds.insert(name);
				}
			}

			static void convert_call(gsc::call& call, translation& result)
			{
				if (!call.is<gsc::expr_function>())
				{
					return;
				}

				if (literal_argument(call, 0) && calls(call, "loadfx"))
				{
					convert_effect_name(call.as<gsc::expr_function>().args->list[0]->as<gsc::expr_string>().value);
					return;
				}

				if (calls(call, "sethintstring") && call.as<gsc::expr_function>().args->list.at(0)->is<gsc::expr_istring>())
				{
					result.hints.insert(call.as<gsc::expr_function>().args->list[0]->as<gsc::expr_istring>().value);
				}

				for (const auto& argument : material_arguments)
				{
					const auto* name = calls(call, argument.function) ? literal_argument(call, argument.index) : nullptr;
					if (name && !name->empty())
					{
						result.materials.insert(*name);
					}
				}
			}

			static void convert_value(const std::string& script, gsc::expr& value, translation& result)
			{
				if (value.is<gsc::expr_string>())
				{
					auto& text = value.as<gsc::expr_string>().value;
					if (script.starts_with("destructible_scripts/") && find_effect(text))
					{
						convert_effect_name(text);
						return;
					}

					find_asset(text, result);
				}
				else if (value.is<gsc::expr_istring>())
				{
					result.strings.insert(value.as<gsc::expr_istring>().value);
				}
				else if (value.is<gsc::expr_identifier>())
				{
					auto& name = value.as<gsc::expr_identifier>().value;
					name = target_identifier(name);
				}
				else if (value.is<gsc::expr_field>())
				{
					auto& name = value.as<gsc::expr_field>().field->value;
					name = target_identifier(name);
				}
				else if (value.is<gsc::expr_call>())
				{
					convert_call(*value.as<gsc::expr_call>().value, result);
				}
				else if (value.is<gsc::expr_method>())
				{
					convert_call(*value.as<gsc::expr_method>().value, result);
				}
			}

			void rewrite(const function_name& name, translation& result)
			{
				for (auto& slot : this->body_of(name).list)
				{
					const auto location = slot->loc();
					visit_statement(slot, [&](gsc::stmt::ptr& statement)
					{
						std::string reason;
						if (this->judge(name, *statement, &reason) != verdict::keep)
						{
							if (!reason.empty())
							{
								ZONETOOL_WARNING("script \"%s\": %s: a statement with %s is left out, IW7 has no counterpart", name.path.data(), name.name.data(),
									reason.data());
							}

							statement.reset();
							return false;
						}

						this->for_each_link(name.path, *statement, [&](const link& resolved, gsc::expr_path& path, gsc::expr_identifier& identifier)
						{
							if (resolved.kind == link_kind::counterpart)
							{
								path.value = resolved.target.path;
								identifier.value = resolved.target.name;
							}
							else if (resolved.kind == link_kind::translated)
							{
								path.value.clear();
								identifier.value = this->target_name(resolved.target);
							}
						});

						visit_expressions(*statement, [&](gsc::expr::ptr& value) { convert_value(name.path, *value, result); });
						return true;
					});

					if (!slot)
					{
						slot = gsc::stmt_empty::make(location);
					}
				}

				for (auto& parameter : this->find_script(name.path)->functions.at(name.name)->params->list)
				{
					parameter->value = target_identifier(parameter->value);
				}
			}

			std::set<std::size_t> prune_root()
			{
				std::set<std::size_t> kept;
				auto& statements = this->body_of(this->root_).list;
				for (auto i = 0u; i < statements.size(); i++)
				{
					if (is_empty(*statements[i]))
					{
						statements[i].reset();
					}
					else
					{
						kept.insert(i);
					}
				}

				std::erase_if(statements, [](const auto& statement) { return !statement; });
				return kept;
			}

			std::string find_untranslated(const std::string& text, const std::set<function_name>& names, const std::set<std::size_t>& kept) const
			{
				const auto tree = parse(this->prefix_, text);
				for (auto& declaration : tree->declarations)
				{
					if (!declaration->is<gsc::decl_function>())
					{
						continue;
					}

					auto& function = declaration->as<gsc::decl_function>();
					if (function.name->value == this->root_.name)
					{
						auto& statements = function.body->block->list;
						for (const auto index : kept)
						{
							statements[index].reset();
						}

						std::erase_if(statements, [](const auto& statement) { return !statement; });
					}
					else if (names.contains({this->prefix_, function.name->value}))
					{
						declaration.reset();
					}
				}

				std::erase_if(tree->declarations, [](const auto& declaration) { return !declaration; });
				return print(*tree);
			}

			void move_function(const function_name& name, gsc::program& tree)
			{
				auto* script = this->find_script(name.path);
				auto* function = script->functions.at(name.name);
				const auto declaration = std::ranges::find_if(script->tree->declarations, [&](const auto& entry) { return entry.get() == function; });
				std::erase_if(function->body->block->list, [](const auto& statement) { return statement->template is<gsc::stmt_empty>(); });
				function->name->value = this->target_name(name);
				tree.declarations.push_back(std::move(*declaration));
			}

			std::string prefix_;
			function_name root_;
			function_name precache_;
			std::set<std::string> generated_;
			std::map<std::string, source_script> scripts_;
			std::set<function_name> unusable_;
		};
	}

	translation translate(const std::string& map)
	{
		return linker(map).run();
	}
}
