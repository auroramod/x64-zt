#include <std_include.hpp>
#include "map_events.hpp"
#include "map_module.hpp"
#include "script_source.hpp"
#include "../clipmap/clip_source.hpp"
#include "../comworld.hpp"
#include "../effects/placement.hpp"
#include "../sound.hpp"
#include "../xmodel.hpp"

#include <t7_iw7/assets/sound.hpp>

namespace zonetool::t7::converter::h1::scripts::map_events
{
	namespace
	{
		namespace arc = script_source::arc;
		using script_source::call;
		using script_source::function;
		using script_source::value;

		const std::unordered_set<std::string> silent_calls // they change nothing that a player sees or hears
		{
			"abs", "array", "arrayinsert", "arrayremovevalue", "assert", "ceil", "clamp", "cos", "distance", "distance2d", "distance2dsquared",
			"distancesquared", "floor", "get_array", "getaiarchetypearray", "getactorarray", "getdvarfloat", "getdvarint", "getdvarstring", "getent",
			"getentarray", "getgametypesetting", "getlocalplayer", "getnodearray", "getplayers", "getspawnerarray", "gettime", "getvehiclenode", "int", "isactor", "isalive",
			"isarray", "isinarray", "isplayer", "issubstr", "istouching", "isvehicle", "randomfloat", "randomfloatrange", "randomint", "randomintrange",
			"on_localplayer_spawned", "randomize", "get", "sessionmodeisonlinegame", "sessionmodeisprivateonlinegame", "sin", "spawnstruct", "strtok", "tolower", "waitforclient",
		};

		const std::unordered_set<std::string> bo3_calls // H1 or another part of the converter does it
		{
			"init", "main", "precache", "register", "setupminimap", // loading, minimap, client fields
			"luiload", // menus
			"connectpaths", "disconnectpaths", "add_ball_return_trigger",
			"getnodesinradius", "setenablenode", "linktraversal", "unlinktraversal", // of BO3 nodes, aipaths makes its own graph
		};

		const std::unordered_set<std::string> bo3_dvars{"phys_buoyancy", "phys_ragdoll_buoyancy"};

		const std::unordered_set<std::string> bo3_settings // of modes and killstreaks that H1 does not have
		{
			"level._effect", "level._enablelastvalidposition", "level.add_raps_drop_locations", "level.add_raps_omit_locations", "level.cleandepositpoints",
			"level.domflagbasefxoverride", "level.destructible_callbacks", "level.disablefxaniminsplitscreencount", "level.domflagcapfxoverride", "level.endgamexcamname", "level.escort_drop_accel", "level.escort_drop_height",
			"level.escort_drop_speed", "level.levelescortdisable", "level.levelkothdisable", "level.end_game_video", "level.end_game_video.duration", "level.end_game_video.name", "level.raps_hurt_trigger_immune_duration_ms", "level.remotemissile_kill_z", "level.team_free_targeting",
			"level.update_escort_robot_path", "level.counter_uav_position_z_offset", "level.cuav_map_x_offset", "level.cuav_map_y_offset", "level.rotator_x_offset",
			"level.rotator_y_offset", "level.satellite_spawn_from_angle_max", "level.satellite_spawn_from_angle_min", "level.uav_z_offset",
			"level.cuav_map_x_percentage", "level.cuav_map_y_percentage", "level.heli_visual_range_override", "level.uav_rotation_radius", "level.uav_rotation_random_offset",
			"level._id_BB421B36", // no BO3 script reads it
			"level.bomb_zone_fixup", // lowers a kill camera, H1 traces its own to the ceiling
			"level.mannequins", // maps/nuketown_x.cpp finds them itself
		};

		struct spawned_object
		{
			std::string classname;
			vec3 origin{};
			vec3 angles{};
			std::string model;
			float radius{};
			float height{};
			float scale{1.0f};
		};

		class reader
		{
		public:
			reader(const map_source& source, const script_source::library& library, translate::translator* translator) : library_(library), translator_(translator)
			{
				if (source.map_ents && source.map_ents->entityString)
				{
					this->entity_text_ = {source.map_ents->entityString, strnlen(source.map_ents->entityString, source.map_ents->numEntityChars)};
				}

				this->only_saves_lights_ = only_saves_lights(source);
				for (const auto* entry : this->library_.entry_points())
				{
					this->time_ = 0.0f;
					this->read_function(*entry);
				}
			}

			const events& found() const
			{
				return this->events_;
			}

			std::set<const function*> find_lost_functions(const std::unordered_set<std::string>& replaced) const // with the functions that they need
			{
				const auto entries = this->library_.entry_points();
				auto reachable = this->find_reachable(replaced);
				std::erase_if(reachable, [&](const function* code) { return std::ranges::contains(entries, code); });

				std::set<const function*> result;
				std::ranges::copy_if(reachable, std::inserter(result, result.end()), [&](const function* code) { return !this->find_lost_calls(*code).empty(); });
				for (std::size_t count = 0; count != result.size();)
				{
					count = result.size();
					std::set<std::pair<std::string, std::string>> variables;
					std::set<const function*> called;
					for (const auto* code : result)
					{
						for (const auto& name : find_level_variables(*code, false))
						{
							variables.emplace(code->script, name);
						}

						called.merge(this->find_called(*code));
					}

					for (const auto* code : reachable)
					{
						const auto is_caller = std::ranges::any_of(this->find_called(*code), [&](const function* target) { return result.contains(target); });
						const auto is_writer = std::ranges::any_of(find_level_variables(*code, true), [&](const std::string& name) { return variables.contains({code->script, name}); });
						if (is_caller || is_writer || called.contains(code))
						{
							result.insert(code);
						}
					}
				}

				return result;
			}

			void report(const std::unordered_set<std::string>& replaced) const
			{
				auto count = 0u;
				for (const auto* entry : this->find_reachable(replaced))
				{
					const auto lost = this->find_lost_calls(*entry);
					if (!lost.empty())
					{
						ZONETOOL_WARNING("map script: BO3 function %s is not converted:%s", entry->label().data(), lost.data());
						count++;
					}
				}

				std::string settings;
				for (const auto& name : this->settings_)
				{
					settings += bo3_settings.contains(name) || this->library_.reads(name) ? "" : " " + name;
				}

				if (!settings.empty())
				{
					ZONETOOL_WARNING("map script: settings without a use in H1:%s", settings.data());
				}

				const auto& found = this->events_;
				ZONETOOL_INFO("map script: %zu models, %zu collision models, %zu kill triggers, %zu out of bounds, %zu trigger sounds, %zu exploders, "
					"%u functions not converted", found.models.size(), found.clips.size(), found.kill_triggers.size(), found.out_of_bounds.size(),
					found.sounds.size(), found.exploders.size(), count);
			}

		private:
			const script_source::library& library_;
			translate::translator* translator_;
			std::string_view entity_text_;
			events events_;
			std::set<const function*> read_;
			std::set<const function*> converted_;
			std::set<const function*> started_;
			std::set<const arc::node*> used_;
			std::set<std::string> settings_;
			std::map<std::string, spawned_object> objects_;
			script_source::variables variables_;
			std::map<std::string, std::string> places_; // variable to targetname
			float time_{};
			bool only_saves_lights_{};

			void read_function(const function& code)
			{
				if (!this->read_.insert(&code).second)
				{
					return;
				}

				auto outer = std::exchange(this->objects_, {});
				auto outer_variables = std::exchange(this->variables_, {});
				auto outer_places = std::exchange(this->places_, {});
				this->read_statements(code, *code.code->body);
				for (const auto& object : this->objects_ | std::views::values)
				{
					this->finish_object(object);
				}

				this->objects_ = std::move(outer);
				this->variables_ = std::move(outer_variables);
				this->places_ = std::move(outer_places);
			}

			bool read_statements(const function& code, const arc::node& node) // false after a wait of unknown length
			{
				switch (node.kind())
				{
				case arc::node::stmt_comp:
					return this->read_statements(code, *static_cast<const arc::stmt_comp&>(node).block);
				case arc::node::stmt_list:
					return std::ranges::all_of(static_cast<const arc::stmt_list&>(node).list, [&](const arc::stmt::ptr& statement)
					{
						return this->read_statements(code, *statement);
					});
				case arc::node::stmt_expr:
					this->read_expression(code, *static_cast<const arc::stmt_expr&>(node).value);
					return true;
				case arc::node::stmt_if:
				{
					const auto& condition = static_cast<const arc::stmt_if&>(node);
					const auto test = script_source::get_call(*condition.test);
					if (test && test->name == "getgametypesetting")
					{
						this->read_statements(code, *condition.body);
					}
					else if ((test && test->name == "isprophuntgametype") || tests_prop_hunt(*condition.test)) // no mode of H1
					{
						for (const auto& call : script_source::find_calls(condition))
						{
							this->used_.insert(call.node);
						}
					}

					return true;
				}
				case arc::node::stmt_wait:
				{
					const auto seconds = script_source::evaluate(*static_cast<const arc::stmt_wait&>(node).time, &this->variables_);
					this->time_ += std::holds_alternative<float>(seconds) ? std::get<float>(seconds) : 0.0f;
					return std::holds_alternative<float>(seconds);
				}
				case arc::node::stmt_waittill:
				case arc::node::stmt_while:
					return false;
				default:
					return true;
				}
			}

			static bool tests_prop_hunt(const arc::expr& test)
			{
				if (test.kind() == arc::node::expr_paren)
				{
					return tests_prop_hunt(*static_cast<const arc::expr_paren&>(test).value);
				}

				if (test.kind() != arc::node::expr_binary)
				{
					return false;
				}

				const auto& binary = static_cast<const arc::expr_binary&>(test);
				return binary.oper == arc::expr_binary::op::eq && script_source::get_variable(*binary.lvalue) == "level.gametype"
					&& script_source::evaluate(*binary.rvalue) == value("prop");
			}

			void read_expression(const function& code, const arc::expr& expression)
			{
				if (expression.kind() == arc::node::expr_assign)
				{
					this->read_assignment(code, static_cast<const arc::expr_assign&>(expression));
				}
				else if (const auto found = script_source::get_call(expression))
				{
					this->read_call(code, *found);
				}
			}

			void read_assignment(const function& code, const arc::expr_assign& assignment)
			{
				const auto is_element = assignment.lvalue->kind() == arc::node::expr_array;
				const auto& target = is_element ? *static_cast<const arc::expr_array&>(*assignment.lvalue).obj : *assignment.lvalue;
				const auto name = script_source::get_variable(target);
				const auto made = script_source::get_call(*assignment.rvalue);
				this->variables_[name] = is_element ? value{} : script_source::evaluate(*assignment.rvalue, &this->variables_);
				if (made && made->space == "struct" && made->name == "get" && made->argument(1) == value("targetname") && std::holds_alternative<std::string>(made->argument(0)))
				{
					this->places_[name] = std::get<std::string>(made->argument(0));
				}

				if (this->time_ > 0.0f)
				{
					return;
				}

				if (name.starts_with("level."))
				{
					this->settings_.insert(name);
				}

				if (made && made->name == "spawn")
				{
					const auto object = make_object(*made);
					if (bo3_settings.contains(name) || (object && !name.starts_with("level.")))
					{
						this->used_.insert(made->node);
					}

					if (object && !name.starts_with("level."))
					{
						if (const auto old = this->objects_.find(name); old != this->objects_.end())
						{
							this->finish_object(old->second);
						}

						this->objects_[name] = *object;
					}
				}
				else if (made && !made->reference)
				{
					this->read_call(code, *made);
				}

				if (name.ends_with(".angles"))
				{
					const auto object = this->objects_.find(name.substr(0, name.size() - 7));
					const auto angles = script_source::evaluate(*assignment.rvalue);
					if (object != this->objects_.end() && std::holds_alternative<vec3>(angles))
					{
						object->second.angles = std::get<vec3>(angles);
					}
				}
			}

			static std::optional<spawned_object> make_object(const call& call)
			{
				const auto classname = call.argument(0);
				const auto origin = call.argument(1);
				const auto radius = call.argument(3);
				const auto height = call.argument(4);
				if (!std::holds_alternative<std::string>(classname) || !std::holds_alternative<vec3>(origin))
				{
					return {};
				}

				spawned_object result{.classname = std::get<std::string>(classname), .origin = std::get<vec3>(origin)};
				result.radius = std::holds_alternative<float>(radius) ? std::get<float>(radius) : 0.0f;
				result.height = std::holds_alternative<float>(height) ? std::get<float>(height) : 0.0f;
				const auto is_trigger = result.classname.starts_with("trigger_radius") && result.radius > 0.0f && result.height > 0.0f;
				return is_trigger || result.classname == "script_model" ? std::optional(result) : std::nullopt;
			}

			void finish_object(const spawned_object& object)
			{
				if (!object.model.empty())
				{
					this->events_.models.push_back({object.model, object.origin, object.angles, object.scale});
				}
			}

			void read_call(const function& code, const call& call)
			{
				if (this->read_timed_call(call) || (this->time_ == 0.0f && (this->read_object_call(code, call) || this->read_fixed_call(call))))
				{
					this->used_.insert(call.node);
					return;
				}

				const auto* target = this->library_.find(code, call);
				if (target && this->translator_ && this->translator_->contains(target) && this->time_ == 0.0f)
				{
					this->translator_->start(code, call);
					this->started_.insert(target);
					return;
				}

				if (!target || !target->code->params->list.empty())
				{
					return;
				}

				if (const auto sound = find_trigger_sound(*target))
				{
					this->converted_.insert(target);
					this->events_.sounds.push_back(*sound);
					return;
				}

				const auto time = this->time_;
				this->read_function(*target);
				this->time_ = call.thread ? time : this->time_;
			}

			bool read_timed_call(const call& call)
			{
				const auto name = call.argument(0);
				const auto place = call.argument(1);
				if (!std::holds_alternative<std::string>(name))
				{
					return false;
				}

				if (call.name == "playsoundatposition" && std::holds_alternative<vec3>(place))
				{
					this->events_.timed_sounds.push_back({std::get<std::string>(name), std::get<vec3>(place), this->time_});
					return true;
				}

				const auto found = call.object && call.thread && call.space == "scene" && call.name == "play" ? this->places_.find(script_source::get_variable(*call.object))
					: this->places_.end();
				if (found == this->places_.end())
				{
					return false;
				}

				this->events_.scenes.push_back({std::get<std::string>(name), found->second, this->time_});
				return true;
			}

			bool read_object_call(const function& code, const call& call)
			{
				const auto found = call.object ? this->objects_.find(script_source::get_variable(*call.object)) : this->objects_.end();
				if (found == this->objects_.end())
				{
					return false;
				}

				auto& object = found->second;
				const auto argument = call.argument(0);
				if (call.name == "setmodel" && std::holds_alternative<std::string>(argument))
				{
					object.model = std::get<std::string>(argument);
					return true;
				}

				if (call.name == "setscale" && std::holds_alternative<float>(argument) && std::get<float>(argument) > 0.0f)
				{
					object.scale = std::get<float>(argument);
					return true;
				}

				const auto* target = this->library_.find(code, call);
				const script_trigger trigger{object.origin, object.radius, object.height};
				if (call.name == "run_oob_trigger")
				{
					this->events_.out_of_bounds.push_back(trigger);
					return true;
				}

				if (target && object.radius > 0.0f && kills_players(*target))
				{
					this->converted_.insert(target);
					this->events_.kill_triggers.push_back(trigger);
					return true;
				}

				return false;
			}

			bool read_fixed_call(const call& call)
			{
				const auto name = call.argument(0);
				if (!std::holds_alternative<std::string>(name))
				{
					return false;
				}

				const auto origin = call.argument(2);
				const auto angles = call.argument(3);
				if (call.name == "spawncollision" && std::holds_alternative<vec3>(origin) && std::holds_alternative<vec3>(angles))
				{
					this->events_.clips.push_back({std::get<std::string>(name), std::get<vec3>(origin), std::get<vec3>(angles)});
					return true;
				}

				const auto from = call.argument(1);
				if (call.name == "move_spawn_point" && std::holds_alternative<vec3>(from) && std::holds_alternative<vec3>(origin) && std::holds_alternative<vec3>(angles))
				{
					this->events_.moved_spawns.push_back({std::get<std::string>(name), std::get<vec3>(from), std::get<vec3>(origin), std::get<vec3>(angles)});
					return true;
				}

				if (call.name == "exploder")
				{
					this->events_.exploders.insert(std::get<std::string>(name));
					return true;
				}

				if (call.name == "setdvar" && std::get<std::string>(name) == "compassmaxrange")
				{
					const auto range = call.argument(1);
					this->events_.compass_range = std::holds_alternative<std::string>(range) ? std::get<std::string>(range)
						: std::holds_alternative<float>(range) ? std::format("{:g}", std::get<float>(range)) : "";
					return !this->events_.compass_range.empty();
				}

				return call.name == "setdvar" && bo3_dvars.contains(std::get<std::string>(name));
			}

			static bool waits_for_trigger(const function& code)
			{
				auto waits = false;
				script_source::walk(*code.code->body, [&](const arc::node& node)
				{
					if (node.kind() == arc::node::stmt_waittill)
					{
						const auto event = script_source::evaluate(*static_cast<const arc::stmt_waittill&>(node).event);
						waits = waits || event == value("trigger");
					}
				});
				return waits;
			}

			static bool kills_players(const function& code)
			{
				const auto calls = script_source::find_calls(*code.code->body);
				return waits_for_trigger(code) && std::ranges::any_of(calls, [](const call& call)
				{
					const auto damage = call.argument(0);
					return call.name == "dodamage" && std::holds_alternative<float>(damage) && std::get<float>(damage) >= 1000.0f;
				});
			}

			static std::optional<trigger_sound> find_trigger_sound(const function& code)
			{
				trigger_sound result{};
				for (const auto& call : script_source::find_calls(*code.code->body))
				{
					const auto name = call.argument(0);
					if ((call.name == "getent" || call.name == "playsound") && std::holds_alternative<std::string>(name))
					{
						(call.name == "getent" ? result.targetname : result.alias) = std::get<std::string>(name);
					}
					else if (!silent_calls.contains(call.name))
					{
						return {};
					}
				}

				script_source::walk(*code.code->body, [&](const arc::node& node)
				{
					if (node.kind() == arc::node::stmt_wait)
					{
						const auto time = script_source::evaluate(*static_cast<const arc::stmt_wait&>(node).time);
						result.wait = std::holds_alternative<float>(time) ? std::get<float>(time) : result.wait;
					}
				});
				return result.targetname.empty() || result.alias.empty() || !waits_for_trigger(code) ? std::nullopt : std::optional(result);
			}

			std::vector<const function*> find_reachable(const std::unordered_set<std::string>& replaced) const
			{
				std::vector<const function*> result;
				std::set<const function*> seen;
				auto waiting = this->library_.entry_points();
				while (!waiting.empty())
				{
					const auto* entry = waiting.back();
					waiting.pop_back();
					if (replaced.contains(entry->label()) || this->converted_.contains(entry) || this->started_.contains(entry) || !seen.insert(entry).second)
					{
						continue;
					}

					result.push_back(entry);
					for (const auto& call : script_source::find_calls(*entry->code->body))
					{
						if (const auto* target = this->library_.find(*entry, call))
						{
							waiting.push_back(target);
						}
					}
				}

				return result;
			}

			bool names_no_exploder(const call& call) const // BO3 finds nothing to start then
			{
				const auto name = call.argument(0);
				return (call.name == "exploder" || call.name == "kill_exploder" || call.name == "stop_exploder") && std::holds_alternative<std::string>(name)
					&& this->entity_text_.find(std::get<std::string>(name)) == std::string_view::npos;
			}

			static bool only_saves_lights(const map_source& source) // BO3 turns off the lamps that a player inside cannot see
			{
				const auto entities = clipmap::read_entities(source);
				return std::ranges::all_of(entities, [&](const iw7::map_entities::entity& trigger)
				{
					const auto* targetname = trigger.get("targetname");
					if (!targetname || *targetname != "clientLightExploder")
					{
						return true;
					}

					const auto* started = trigger.get("script_exploder_radiant");
					const auto* name = started ? started : trigger.get("script_stop_exploder_radiant");
					return name && comworld::only_turns_lights_off(source.com_world, *name)
						&& std::ranges::none_of(effects::read_placements(source), [&](const effects::placement& place)
						{
							return std::ranges::contains(place.exploders, *name, &effects::exploder::name);
						});
				});
			}

			std::set<const function*> find_called(const function& code) const
			{
				std::set<const function*> result;
				for (const auto& call : script_source::find_calls(*code.code->body))
				{
					if (const auto* target = this->library_.find(code, call))
					{
						result.insert(target);
					}
				}

				return result;
			}

			static std::set<std::string> find_level_variables(const function& code, const bool written)
			{
				std::set<std::string> result;
				const auto add = [&](const arc::node& node)
				{
					const auto name = node.kind() == arc::node::expr_field ? script_source::get_variable(static_cast<const arc::expr&>(node)) : "";
					if (name.starts_with("level."))
					{
						result.insert(name);
					}
				};

				script_source::walk(*code.code->body, [&](const arc::node& node)
				{
					if (!written)
					{
						add(node);
					}
					else if (node.kind() == arc::node::expr_assign)
					{
						script_source::walk(*static_cast<const arc::expr_assign&>(node).lvalue, add);
					}
				});
				return result;
			}

			std::string find_lost_calls(const function& code) const
			{
				std::set<std::string> names;
				for (const auto& call : script_source::find_calls(*code.code->body))
				{
					const auto is_radiant_exploder = call.name == "playradiantexploder" || call.name == "stopradiantexploder";
					const auto is_known = (this->only_saves_lights_ && is_radiant_exploder) || silent_calls.contains(call.name) || bo3_calls.contains(call.name) || this->used_.contains(call.node);
					if (!is_known && !this->library_.find(code, call) && !this->names_no_exploder(call))
					{
						names.insert(call.name.empty() ? "a function pointer" : call.name);
					}
				}

				std::string result;
				for (const auto& name : names)
				{
					result += " " + name;
				}

				return result;
			}
		};

		struct map_scripts
		{
			std::unique_ptr<script_source::library> library;
			std::unique_ptr<translate::translator> translator;
			std::unique_ptr<reader> events;
		};

		map_scripts current;

		std::unordered_set<std::string> get_replaced(const map_source& source)
		{
			const auto* module = map_module::find(source);
			return module ? module->replaced : std::unordered_set<std::string>{};
		}

		const map_scripts& get_scripts(const map_source& source)
		{
			if (current.events)
			{
				return current;
			}

			const translate::assets assets
			{
				.model = [](const std::string& name) { return xmodel::use(iw7::find_asset<XModel>(ASSET_TYPE_XMODEL, name.data())); },
				.effect = [](const std::string& name) { return effects::use(name.data()); },
				.sound = [](const std::string& name) { return iw7::sound::find(name) ? sound::use(name) : ""; },
			};

			current.library = std::make_unique<script_source::library>(source);
			const reader first(source, *current.library, nullptr);
			current.translator = std::make_unique<translate::translator>(*current.library, first.find_lost_functions(get_replaced(source)), assets,
				std::format("maps\\mp\\{}", source.map));
			current.events = std::make_unique<reader>(source, *current.library, current.translator.get());
			return current;
		}

		const reader& get_reader(const map_source& source)
		{
			return *get_scripts(source).events;
		}
	}

	const events& get(const map_source& source)
	{
		return get_reader(source).found();
	}

	const translate::translator& translated(const map_source& source)
	{
		return *get_scripts(source).translator;
	}

	void report(const map_source& source)
	{
		get_reader(source).report(get_replaced(source));
	}

	void clear()
	{
		current = {};
	}
}
