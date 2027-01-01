#include <std_include.hpp>
#include "translate.hpp"

namespace zonetool::t7::converter::h1::scripts::translate
{
	namespace arc = script_source::arc;
	using script_source::call;
	using script_source::function;

	namespace
	{
		const std::unordered_set<std::string> same_calls{ // the same arguments in H1
			"abs", "angleclamp180", "anglestoforward", "anglestoright", "anglestoup", "bullettrace", "ceil", "cos", "delete", "disconnectpaths", "distance", "distance2d",
			"distance2dsquared", "distancesquared", "enablelinkto", "float", "floor", "getent", "getentarray", "getorigin", "gettagorigin", "gettagangles", "gettime",
			"ghost", "hide", "int", "isalive", "isarray", "isplayer", "isstring", "issubstr", "istouching", "length", "lengthsquared", "linkto", "max", "min", "movex",
			"movey", "movez", "moveto", "notsolid", "randomfloat", "randomfloatrange", "randomint", "randomintrange", "rotatepitch", "rotateroll", "rotateto",
			"rotatevelocity", "rotateyaw", "setdvar", "show", "sin", "solid", "spawnstruct", "sqrt", "stopsounds", "strtok", "tolower", "toupper", "unlink",
			"vectordot", "vectornormalize", "vectortoangles",
		};

		const std::unordered_map<std::string, std::string> helper_calls{ // by the namespace of BO3, "" is the engine
			{"::playsound", "play_alias"}, {"::playloopsound", "loop_alias"}, {"::stopsound", "stop_alias"}, {"::stoploopsound", "stop_loop"},
			{"::playsoundatposition", "play_alias_at"}, {"::arrayremoveindex", "remove_index"}, {"::arrayremovevalue", "remove_value"},
			{"::arrayinsert", "insert_value"}, {"::isinarray", "is_in_array"}, {"::arraycombine", "combine_arrays"}, {"::clamp", "clamp_value"},
			{"::getdvarint", "get_dvar_int"}, {"::getdvarfloat", "get_dvar_float"}, {"::getdvarstring", "get_dvar_string"},
			{"struct::get", "find_struct"}, {"struct::get_array", "find_structs"}, {"array::filter", "filter_array"}, {"array::random", "pick_random"},
			{"array::randomize", "randomize_array"}, {"array::exclude", "exclude_values"}, {"array::thread_all", "thread_all"},
			{"util::waittill_notify_or_timeout", "wait_for_notify"}, {"clientfield::set", "set_client_field"}, {"clientfield::register", "register_server_field"},
		};

		const std::unordered_map<std::string, std::string> client_calls{ // the first argument is the number of the local player
			{"::playsound", "play_client_sound"}, {"::soundplaying", "is_client_sound_playing"}, {"::getknownlength", "get_client_sound_length"},
			{"::getplaybacktime", "get_client_sound_time"}, {"::getlocalplayer", "get_local_player"}, {"::spawn", "spawn_client_place"},
			{"::delete", "delete_client_place"}, {"struct::delete", "delete_client_place"}, {"array::get_all_closest", "sort_by_distance"},
			{"clientfield::register", "register_client_field"},
		};

		const std::unordered_set<std::string> scene_calls{"add_scene_func", "init", "play"};
		const std::unordered_set<std::string> changing_helpers{"remove_index", "remove_value", "insert_value"};
		const std::unordered_set<std::string> sound_helpers{"play_alias", "loop_alias", "stop_alias", "play_alias_at", "play_client_sound"};

		const std::map<std::string, std::string> helper_code{
			{"play_alias", R"(
play_alias( alias )
{
    if ( isdefined( level.bo3_sounds[alias] ) )
        self playsound( level.bo3_sounds[alias] );
}
)"},
			{"loop_alias", R"(
loop_alias( alias )
{
    if ( isdefined( level.bo3_sounds[alias] ) )
        self playloopsound( level.bo3_sounds[alias] );
}
)"},
			{"stop_alias", R"(
stop_alias( alias )
{
    if ( isdefined( level.bo3_sounds[alias] ) )
        self stopsound( level.bo3_sounds[alias] );
}
)"},
			{"stop_loop", R"(
stop_loop( seconds )
{
    self stoploopsound();
}
)"},
			{"play_alias_at", R"(
play_alias_at( alias, origin )
{
    if ( isdefined( level.bo3_sounds[alias] ) )
        playsoundatpos( origin, level.bo3_sounds[alias] );
}
)"},
			{"register_server_field", R"(
register_server_field( scope, name, version, bits, type )
{
}
)"},
			{"register_client_field", R"(
register_client_field( scope, name, version, bits, type, code, host_only, has_old_value )
{
    level.client_field_code[name] = code;
}
)"},
			{"set_client_field", R"(
set_client_field( name, value )
{
    old = 0;

    if ( isdefined( level.client_fields[name] ) )
        old = level.client_fields[name];

    level.client_fields[name] = value;

    if ( old != value && isdefined( level.client_field_code[name] ) )
        self thread [[ level.client_field_code[name] ]]( 0, old, value, 0, 0, name, 0 );
}
)"},
			{"play_client_sound", R"(
play_client_sound( client, alias, origin )
{
    if ( !isdefined( level.bo3_sounds[alias] ) )
        return 0;

    if ( !isdefined( level.client_sounds ) )
        level.client_sounds = [];

    played = spawnstruct();
    played.start = gettime();
    played.length = lookupsoundlength( level.bo3_sounds[alias] );
    playsoundatpos( origin, level.bo3_sounds[alias] );
    number = level.client_sounds.size + 1;
    level.client_sounds[number] = played;
    return number;
}
)"},
			{"is_client_sound_playing", R"(
is_client_sound_playing( number )
{
    return number > 0 && gettime() - level.client_sounds[number].start < level.client_sounds[number].length;
}
)"},
			{"get_client_sound_length", R"(
get_client_sound_length( number )
{
    return level.client_sounds[number].length;
}
)"},
			{"get_client_sound_time", R"(
get_client_sound_time( number )
{
    return gettime() - level.client_sounds[number].start;
}
)"},
			{"get_local_player", R"(
get_local_player( client )
{
    if ( isdefined( level.players ) && level.players.size > 0 )
        return level.players[0];

    place = spawnstruct();
    place.origin = ( 0, 0, 0 );
    return place;
}
)"},
			{"spawn_client_place", R"(
spawn_client_place( client, origin )
{
    place = spawnstruct();
    place.origin = origin;
    return place;
}
)"},
			{"delete_client_place", R"(
delete_client_place()
{
    self notify( "death" );
}
)"},
			{"sort_by_distance", R"(
sort_by_distance( origin, list )
{
    for ( i = 1; i < list.size; i++ )
    {
        place = list[i];

        for ( j = i; j > 0 && distancesquared( origin, place.origin ) < distancesquared( origin, list[j - 1].origin ); j-- )
            list[j] = list[j - 1];

        list[j] = place;
    }

    return list;
}
)"},
			{"is_same", R"(
is_same( a, b )
{
    if ( !isdefined( a ) || !isdefined( b ) )
        return !isdefined( a ) && !isdefined( b );

    return a == b;
}
)"},
			{"remove_index", R"(
remove_index( list, index, keep_keys )
{
    result = [];

    foreach ( key, value in list )
    {
        if ( isstring( key ) && key != index )
            result[key] = value;
        else if ( !isstring( key ) && key != index )
            result[result.size] = value;
    }

    return result;
}
)"},
			{"remove_value", R"(
remove_value( list, removed, keep_keys )
{
    result = [];

    foreach ( value in list )
    {
        if ( value != removed )
            result[result.size] = value;
    }

    return result;
}
)"},
			{"insert_value", R"(
insert_value( list, inserted, index )
{
    for ( i = list.size; i > index; i-- )
        list[i] = list[i - 1];

    list[index] = inserted;
    return list;
}
)"},
			{"is_in_array", R"(
is_in_array( list, searched )
{
    foreach ( value in list )
    {
        if ( value == searched )
            return 1;
    }

    return 0;
}
)"},
			{"combine_arrays", R"(
combine_arrays( first, second, allow_double, keep_keys )
{
    foreach ( value in second )
        first[first.size] = value;

    return first;
}
)"},
			{"clamp_value", R"(
clamp_value( value, low, high )
{
    return min( max( value, low ), high );
}
)"},
			{"get_dvar_int", R"(
get_dvar_int( name, default_value )
{
    value = getdvar( name );

    if ( value == "" && isdefined( default_value ) )
        return default_value;

    return int( value );
}
)"},
			{"get_dvar_float", R"(
get_dvar_float( name, default_value )
{
    value = getdvar( name );

    if ( value == "" && isdefined( default_value ) )
        return default_value;

    return float( value );
}
)"},
			{"get_dvar_string", R"(
get_dvar_string( name, default_value )
{
    value = getdvar( name );

    if ( value == "" && isdefined( default_value ) )
        return default_value;

    return value;
}
)"},
			{"filter_array", R"(
filter_array( list, keep_keys, test, a, b, c )
{
    result = [];

    foreach ( value in list )
    {
        if ( isdefined( c ) )
            keep = [[ test ]]( value, a, b, c );
        else if ( isdefined( b ) )
            keep = [[ test ]]( value, a, b );
        else if ( isdefined( a ) )
            keep = [[ test ]]( value, a );
        else
            keep = [[ test ]]( value );

        if ( keep )
            result[result.size] = value;
    }

    return result;
}
)"},
			{"pick_random", R"(
pick_random( list )
{
    values = [];

    foreach ( value in list )
        values[values.size] = value;

    if ( values.size > 0 )
        return values[randomint( values.size )];

    return undefined;
}
)"},
			{"randomize_array", R"(
randomize_array( list )
{
    for ( i = 0; i < list.size; i++ )
    {
        other = randomint( list.size );
        value = list[i];
        list[i] = list[other];
        list[other] = value;
    }

    return list;
}
)"},
			{"exclude_values", R"(
exclude_values( list, excluded )
{
    if ( !isarray( excluded ) )
        excluded = [ excluded ];

    result = [];

    foreach ( value in list )
    {
        keep = 1;

        foreach ( other in excluded )
        {
            if ( value == other )
                keep = 0;
        }

        if ( keep )
            result[result.size] = value;
    }

    return result;
}
)"},
			{"thread_all", R"(
thread_all( list, code, a, b, c )
{
    foreach ( value in list )
    {
        if ( isdefined( c ) )
            value thread [[ code ]]( a, b, c );
        else if ( isdefined( b ) )
            value thread [[ code ]]( a, b );
        else if ( isdefined( a ) )
            value thread [[ code ]]( a );
        else
            value thread [[ code ]]();
    }
}
)"},
			{"wait_for_notify", R"(
wait_for_notify( event, seconds )
{
    done = spawnstruct();
    done endon( "done" );
    self thread pass_notify( event, done );
    wait( seconds );
}

pass_notify( event, done )
{
    self waittill( event );
    done notify( "done" );
}
)"},
		};

		template <typename T>
		const T& get(const arc::node& node)
		{
			return static_cast<const T&>(node);
		}

		std::string quote(const std::string& text)
		{
			std::string result = "\"";
			for (const auto letter : text)
			{
				result += letter == '\n' ? "\\n" : letter == '"' || letter == '\\' ? std::string{'\\', letter} : std::string(1, letter);
			}

			return result + "\"";
		}

		std::string rename(const std::string& name) // _id_ names are hashes to the compiler
		{
			return name.starts_with("_id_") ? "bo3_" + name.substr(4) : name;
		}

		bool is_client_script(const function& code)
		{
			return code.script.ends_with(".csc");
		}

		std::string make_name(const function& code)
		{
			std::string script = code.script.substr(code.script.find_last_of("/\\") + 1);
			const auto is_client = is_client_script(code);
			script.resize(script.find('.'));
			return script + (is_client ? "_client_" : "_") + rename(code.name);
		}

		const arc::node* get_parameter(const arc::expr& parameter)
		{
			if (parameter.kind() == arc::node::expr_assign)
			{
				return get<arc::expr_assign>(parameter).lvalue.get();
			}

			return parameter.kind() == arc::node::expr_reference ? get<arc::expr_reference>(parameter).name.get() : &parameter;
		}

		std::set<std::string> find_switch_variables(const function& code)
		{
			std::set<std::string> result;
			script_source::walk(*code.code->body, [&](const arc::node& node)
			{
				if (node.kind() != arc::node::stmt_switch)
				{
					return;
				}

				script_source::walk(*get<arc::stmt_switch>(node).body, [&](const arc::node& entry)
				{
					const auto* target = entry.kind() == arc::node::expr_assign ? get<arc::expr_assign>(entry).lvalue.get() : nullptr;
					if (target && target->kind() == arc::node::expr_identifier)
					{
						result.insert(script_source::get_variable(*target));
					}
				});
			});
			return result;
		}

		bool changes(const function& code, const std::string& parameter)
		{
			auto result = false;
			script_source::walk(*code.code->body, [&](const arc::node& node)
			{
				if (node.kind() == arc::node::expr_assign)
				{
					const auto* target = get<arc::expr_assign>(node).lvalue.get();
					while (target->kind() == arc::node::expr_array)
					{
						target = get<arc::expr_array>(*target).obj.get();
					}

					result = result || script_source::get_variable(*target) == parameter;
				}
				else if (node.kind() == arc::node::expr_call)
				{
					const auto found = script_source::get_call(static_cast<const arc::expr&>(node));
					const auto helper = found && !found->arguments->empty() ? helper_calls.find("::" + found->name) : helper_calls.end();
					result = result || (helper != helper_calls.end() && changing_helpers.contains(helper->second)
						&& script_source::get_variable(*found->arguments->front()) == parameter);
				}
			});
			return result;
		}
	}

	class writer
	{
	public:
		writer(const translator& owner, const std::set<const function*>& functions, const function& caller)
			: owner_(owner), functions_(functions), caller_(caller)
		{
		}

		translator::code result{};
		std::set<std::string> missing;

		std::string write_function()
		{
			std::string parameters;
			std::string defaults;
			for (const auto& entry : this->caller_.code->params->list)
			{
				const auto name = this->write(*static_cast<const arc::expr*>(get_parameter(*entry)));
				if (entry->kind() == arc::node::expr_reference && changes(this->caller_, script_source::get_variable(*static_cast<const arc::expr*>(get_parameter(*entry)))))
				{
					this->boxes_.insert(name);
				}
				else if (entry->kind() == arc::node::expr_assign)
				{
					defaults += std::format("    if ( !isdefined( {0} ) )\n        {0} = {1};\n\n", name, this->write(*get<arc::expr_assign>(*entry).rvalue));
				}

				parameters += (parameters.empty() ? " " : ", ") + name;
			}

			for (const auto& name : find_switch_variables(this->caller_))
			{
				defaults += parameters.contains(rename(name)) ? "" : std::format("    {} = undefined;\n", rename(name)); // H1 forgets it after the switch
			}

			const auto body = this->write_list(*this->caller_.code->body->block, 1);
			return std::format("\n{}({})\n{{\n{}{}}}\n", make_name(this->caller_), parameters.empty() ? "" : parameters + " ", defaults, body);
		}

		std::string write_statement(const arc::expr& expression, const int depth)
		{
			return this->write_expression_statement(expression, depth);
		}

	private:
		const translator& owner_;
		const std::set<const function*>& functions_;
		const function& caller_;
		std::set<std::string> boxes_; // arrays that the function changes for its caller
		std::vector<std::string> before_;
		std::vector<std::string> after_;
		unsigned int box_count_{};
		bool can_box_{};

		std::string lose(const std::string& what)
		{
			this->missing.insert(what);
			return "undefined";
		}

		static std::string indent(const int depth)
		{
			return std::string(depth * 4, ' ');
		}

		std::string write_arguments(const std::vector<arc::expr::ptr>& arguments)
		{
			std::string text;
			for (const auto& argument : arguments)
			{
				text += (text.empty() ? " " : ", ") + this->write(*argument);
			}

			return text.empty() ? "()" : "(" + text + " )";
		}

		std::string write_own_arguments(const function& target, const std::vector<arc::expr::ptr>& arguments)
		{
			std::string text;
			const auto& parameters = target.code->params->list;
			for (std::size_t i = 0; i < arguments.size(); i++)
			{
				auto value = this->write(*arguments[i]);
				const auto is_reference = i < parameters.size() && parameters[i]->kind() == arc::node::expr_reference
					&& changes(target, script_source::get_variable(*static_cast<const arc::expr*>(get_parameter(*parameters[i]))));
				if (is_reference && !this->can_box_)
				{
					return this->lose("a changed argument of " + target.name);
				}

				if (is_reference)
				{
					const auto box = std::format("box_{}", this->box_count_++);
					this->before_.push_back(std::format("{} = spawnstruct();", box));
					this->before_.push_back(std::format("{}.value = {};", box, value));
					this->after_.push_back(std::format("{} = {}.value;", value, box));
					value = box;
				}

				text += (text.empty() ? " " : ", ") + value;
			}

			return text.empty() ? "()" : "(" + text + " )";
		}

		std::string write_effect_call(const call& call, const std::string& prefix)
		{
			const auto name = call.argument(0);
			const auto effect = std::holds_alternative<std::string>(name) ? this->owner_.assets_.effect(std::get<std::string>(name)) : "";
			if (effect.empty())
			{
				return this->lose(call.name);
			}

			this->result.effects.insert(effect);
			std::string arguments = std::format("( level._effect[{}]", quote(effect));
			for (std::size_t i = 1; i < call.arguments->size(); i++)
			{
				arguments += ", " + this->write(*(*call.arguments)[i]);
			}

			return prefix + call.name + arguments + " )";
		}

		std::string write_model_call(const call& call, const std::string& prefix)
		{
			const auto name = call.argument(0);
			const auto model = !std::holds_alternative<std::string>(name) ? "" : std::get<std::string>(name) == "tag_origin" ? "tag_origin"
				: this->owner_.assets_.model(std::get<std::string>(name));
			if (model.empty())
			{
				return this->lose(call.name);
			}

			this->result.models.insert(model);
			return std::format("{}setmodel( {} )", prefix, quote(model));
		}

		std::string write_spawn(const call& call, const std::string& prefix)
		{
			const auto classname = call.argument(0);
			if (!std::holds_alternative<std::string>(classname) || call.arguments->size() < 2)
			{
				return this->lose("spawn");
			}

			std::string arguments = "( " + quote(std::get<std::string>(classname)) + ", " + this->write(*(*call.arguments)[1]);
			for (std::size_t i = 2; std::get<std::string>(classname).starts_with("trigger_radius") && i < call.arguments->size(); i++) // else the angles
			{
				arguments += ", " + this->write(*(*call.arguments)[i]);
			}

			return prefix + "spawn" + arguments + " )";
		}

		std::string write_call(const arc::expr& expression)
		{
			const auto found = script_source::get_call(expression);
			if (!found || (found->name.empty() && !found->arguments))
			{
				return this->lose("a call");
			}

			const auto prefix = (found->object ? this->write(*found->object) + " " : "") + (found->thread ? "thread " : "");
			if (found->name.empty())
			{
				return this->write_pointer_call(expression, prefix);
			}

			if (const auto* target = this->owner_.library_.find(this->caller_, *found))
			{
				return this->functions_.contains(target) ? prefix + make_name(*target) + this->write_own_arguments(*target, *found->arguments) : this->lose(found->name);
			}

			if (found->space == "scene" && scene_calls.contains(found->name))
			{
				this->result.plays_scenes = true;
				return std::format("{}{}::{}{}{}", prefix, this->owner_.map_script_, found->name == "add_scene_func" ? "" : "scene_", found->name, this->write_arguments(*found->arguments));
			}

			if (const auto client = is_client_script(this->caller_) ? client_calls.find(found->space + "::" + found->name) : client_calls.end(); client != client_calls.end())
			{
				this->use_helper(client->second);
				return prefix + client->second + this->write_arguments(*found->arguments);
			}

			if (found->space.empty() && !is_client_script(this->caller_) && (found->name == "playfx" || found->name == "playfxontag"))
			{
				return this->write_effect_call(*found, prefix);
			}

			if (found->space.empty() && found->name == "setmodel")
			{
				return this->write_model_call(*found, prefix);
			}

			if (found->space.empty() && found->name == "spawn")
			{
				return this->write_spawn(*found, prefix);
			}

			if (found->space.empty() && found->name == "array")
			{
				return this->write_array(*found->arguments);
			}

			if (found->space.empty() && found->object && found->name == "isplayer")
			{
				return std::format("isplayer( {} )", this->write(*found->object));
			}

			if (found->space.empty() && is_client_script(this->caller_) && (found->name == "getent" || found->name == "getentarray") && found->arguments->size() == 3)
			{
				return std::format("{}( {}, {} )", found->name, this->write(*(*found->arguments)[1]), this->write(*(*found->arguments)[2])); // without the local player
			}

			if (found->space.empty() && same_calls.contains(found->name))
			{
				return prefix + found->name + this->write_arguments(*found->arguments);
			}

			const auto helper = helper_calls.find(found->space + "::" + found->name);
			if (helper == helper_calls.end())
			{
				return this->lose(found->space.empty() ? found->name : found->space + "::" + found->name);
			}

			this->use_helper(helper->second);
			if (helper->second == "find_struct" || helper->second == "find_structs")
			{
				this->result.plays_scenes = true;
				return std::format("{}{}::{}{}", prefix, this->owner_.map_script_, helper->second, this->write_arguments(*found->arguments));
			}

			const auto text = prefix + helper->second + this->write_arguments(*found->arguments);
			return changing_helpers.contains(helper->second) && !found->arguments->empty() ? std::format("{} = {}", this->write(*found->arguments->front()), text) : text;
		}

		void use_helper(const std::string& name)
		{
			this->result.helpers.insert(name);
			this->result.plays_sounds = this->result.plays_sounds || sound_helpers.contains(name);
		}

		std::string write_pointer_call(const arc::expr& expression, const std::string& prefix)
		{
			const auto& target = expression.kind() == arc::node::expr_call ? *get<arc::expr_call>(expression).value : *get<arc::expr_method>(expression).value;
			if (target.kind() != arc::node::expr_pointer)
			{
				return this->lose("a call");
			}

			const auto& pointer = get<arc::expr_pointer>(target);
			return std::format("{}[[ {} ]]{}", prefix, this->write(*pointer.func), this->write_arguments(pointer.args->list));
		}

		std::string write_array(const std::vector<arc::expr::ptr>& values)
		{
			std::string text;
			for (const auto& value : values)
			{
				text += (text.empty() ? " " : ", ") + this->write(*value);
			}

			return text.empty() ? "[]" : "[" + text + " ]";
		}

		std::string write_binary(const arc::expr_binary& binary)
		{
			using op = arc::expr_binary::op;
			const auto left = this->write(*binary.lvalue);
			const auto right = this->write(*binary.rvalue);
			if (binary.oper == op::seq || binary.oper == op::sne)
			{
				this->use_helper("is_same");
				return std::format("{}is_same( {}, {} )", binary.oper == op::sne ? "!" : "", left, right);
			}

			static const std::map<op, std::string_view> names{{op::eq, "=="}, {op::ne, "!="}, {op::le, "<="}, {op::ge, ">="}, {op::lt, "<"}, {op::gt, ">"}, {op::add, "+"},
				{op::sub, "-"}, {op::mul, "*"}, {op::div, "/"}, {op::mod, "%"}, {op::shl, "<<"}, {op::shr, ">>"}, {op::bwor, "|"}, {op::bwand, "&"},
				{op::bwexor, "^"}, {op::bool_or, "||"}, {op::bool_and, "&&"}};
			return std::format("( {} {} {} )", left, names.at(binary.oper), right);
		}

		std::string write_field(const arc::expr& expression)
		{
			const auto& field = get<arc::expr_field>(expression);
			if (script_source::get_variable(expression) == "level.inprematchperiod")
			{
				return "!maps\\mp\\_utility::gameflag( \"prematch_done\" )";
			}

			return this->write(*field.obj) + "." + rename(field.field->value);
		}

		std::string write(const arc::expr& expression)
		{
			switch (expression.kind())
			{
			case arc::node::expr_paren:
				return this->write(*get<arc::expr_paren>(expression).value);
			case arc::node::expr_true:
				return "1";
			case arc::node::expr_false:
				return "0";
			case arc::node::expr_integer:
				return get<arc::expr_integer>(expression).value;
			case arc::node::expr_float:
				return get<arc::expr_float>(expression).value;
			case arc::node::expr_string:
			{
				const auto& text = get<arc::expr_string>(expression).value;
				this->result.texts.insert(text);
				return quote(text);
			}
			case arc::node::expr_hash:
				return quote(get<arc::expr_hash>(expression).value);
			case arc::node::expr_identifier:
			{
				const auto name = rename(get<arc::expr_identifier>(expression).value);
				return this->boxes_.contains(name) ? name + ".value" : name;
			}
			case arc::node::expr_level:
				return "level";
			case arc::node::expr_self:
				return "self";
			case arc::node::expr_game:
				return "game";
			case arc::node::expr_undefined:
				return "undefined";
			case arc::node::expr_empty_array:
				return "[]";
			case arc::node::expr_vector:
			{
				const auto& vector = get<arc::expr_vector>(expression);
				return std::format("( {}, {}, {} )", this->write(*vector.x), this->write(*vector.y), this->write(*vector.z));
			}
			case arc::node::expr_vectorscale:
			{
				const auto& scaled = get<arc::expr_vectorscale>(expression);
				return std::format("( {} * {} )", this->write(*scaled.arg1), this->write(*scaled.arg2));
			}
			case arc::node::expr_size:
				return this->write(*get<arc::expr_size>(expression).obj) + ".size";
			case arc::node::expr_field:
				return this->write_field(expression);
			case arc::node::expr_array:
			{
				const auto& array = get<arc::expr_array>(expression);
				return std::format("{}[{}]", this->write(*array.obj), this->write(*array.key));
			}
			case arc::node::expr_reference:
			{
				const auto target = script_source::get_call(expression);
				const auto* code = this->owner_.library_.find(this->caller_, *target);
				if (const auto client = is_client_script(this->caller_) ? client_calls.find(target->space + "::" + target->name) : client_calls.end(); !code && client != client_calls.end())
				{
					this->use_helper(client->second);
					return "::" + client->second;
				}

				return code && this->functions_.contains(code) ? "::" + make_name(*code) : this->lose(target->name);
			}
			case arc::node::expr_gettime:
				return "gettime()";
			case arc::node::expr_abs:
				return std::format("abs( {} )", this->write(*get<arc::expr_abs>(expression).arg));
			case arc::node::expr_vectortoangles:
				return std::format("vectortoangles( {} )", this->write(*get<arc::expr_vectortoangles>(expression).arg));
			case arc::node::expr_angleclamp180:
				return std::format("angleclamp180( {} )", this->write(*get<arc::expr_angleclamp180>(expression).arg));
			case arc::node::expr_anglestoforward:
				return std::format("anglestoforward( {} )", this->write(*get<arc::expr_anglestoforward>(expression).arg));
			case arc::node::expr_anglestoright:
				return std::format("anglestoright( {} )", this->write(*get<arc::expr_anglestoright>(expression).arg));
			case arc::node::expr_anglestoup:
				return std::format("anglestoup( {} )", this->write(*get<arc::expr_anglestoup>(expression).arg));
			case arc::node::expr_isdefined:
				return std::format("isdefined( {} )", this->write(*get<arc::expr_isdefined>(expression).value));
			case arc::node::expr_complement:
				return "~" + this->write(*get<arc::expr_complement>(expression).rvalue);
			case arc::node::expr_negate:
				return "-" + this->write(*get<arc::expr_negate>(expression).rvalue);
			case arc::node::expr_not:
				return "!" + this->write(*get<arc::expr_not>(expression).rvalue);
			case arc::node::expr_binary:
				return this->write_binary(get<arc::expr_binary>(expression));
			case arc::node::expr_ternary:
			{
				const auto& ternary = get<arc::expr_ternary>(expression);
				return std::format("( {} ? {} : {} )", this->write(*ternary.test), this->write(*ternary.true_expr), this->write(*ternary.false_expr));
			}
			case arc::node::expr_const:
			{
				const auto& constant = get<arc::expr_const>(expression);
				return std::format("{} = {}", rename(constant.lvalue->value), this->write(*constant.rvalue));
			}
			case arc::node::expr_assign:
			{
				constexpr std::array operators{"=", "+=", "-=", "*=", "/=", "%=", "<<=", ">>=", "|=", "&=", "^="};
				const auto& assignment = get<arc::expr_assign>(expression);
				if (assignment.lvalue->kind() == arc::node::expr_field && get<arc::expr_field>(*assignment.lvalue).field->value == "takedamage")
				{
					return std::format("{} setcandamage( {} )", this->write(*get<arc::expr_field>(*assignment.lvalue).obj), this->write(*assignment.rvalue));
				}

				return std::format("{} {} {}", this->write(*assignment.lvalue), operators[static_cast<std::size_t>(assignment.oper)], this->write(*assignment.rvalue));
			}
			case arc::node::expr_increment:
				return this->write(*get<arc::expr_increment>(expression).lvalue) + "++";
			case arc::node::expr_decrement:
				return this->write(*get<arc::expr_decrement>(expression).lvalue) + "--";
			case arc::node::expr_call:
			case arc::node::expr_method:
				return this->write_call(expression);
			default:
				return this->lose(std::format("expression {}", static_cast<int>(expression.kind())));
			}
		}

		std::string write_expression_statement(const arc::expr& expression, const int depth)
		{
			this->can_box_ = true;
			const auto line = this->write(expression);
			this->can_box_ = false;
			std::string text;
			for (const auto& entry : std::exchange(this->before_, {}))
			{
				text += indent(depth) + entry + "\n";
			}

			text += indent(depth) + line + ";\n";
			for (const auto& entry : std::exchange(this->after_, {}))
			{
				text += indent(depth) + entry + "\n";
			}

			return text;
		}

		std::string write_list(const arc::stmt_list& list, const int depth)
		{
			std::string text;
			for (const auto& statement : list.list)
			{
				text += this->write(*statement, depth);
			}

			return text;
		}

		std::string write_block(const arc::stmt& body, const int depth)
		{
			return std::format("{0}{{\n{1}{0}}}\n", indent(depth), this->write(body, depth + 1));
		}

		std::string write_event(const arc::expr& event, const arc::expr_arguments* arguments)
		{
			std::string text = "( " + this->write(event);
			for (const auto& argument : arguments ? std::span<const arc::expr::ptr>(arguments->list) : std::span<const arc::expr::ptr>())
			{
				text += ", " + this->write(*argument);
			}

			return text + " );\n";
		}

		std::string write_inline(const arc::stmt* statement)
		{
			return statement && statement->kind() == arc::node::stmt_expr ? this->write(*get<arc::stmt_expr>(*statement).value) : "";
		}

		std::string write_test(const arc::expr* test)
		{
			return test && test->kind() != arc::node::expr_empty ? this->write(*test) : "";
		}

		std::string write(const arc::stmt& statement, const int depth)
		{
			const auto start = indent(depth);
			switch (statement.kind())
			{
			case arc::node::stmt_empty:
			case arc::node::stmt_dev:
				return "";
			case arc::node::stmt_list:
				return this->write_list(get<arc::stmt_list>(statement), depth);
			case arc::node::stmt_comp:
				return this->write_list(*get<arc::stmt_comp>(statement).block, depth);
			case arc::node::stmt_expr:
				return this->write_expression_statement(*get<arc::stmt_expr>(statement).value, depth);
			case arc::node::stmt_endon:
			{
				const auto& endon = get<arc::stmt_endon>(statement);
				return start + this->write(*endon.obj) + " endon" + this->write_event(*endon.event, nullptr);
			}
			case arc::node::stmt_notify:
			{
				const auto& notify = get<arc::stmt_notify>(statement);
				return start + this->write(*notify.obj) + " notify" + this->write_event(*notify.event, notify.args.get());
			}
			case arc::node::stmt_waittill:
			{
				const auto& waittill = get<arc::stmt_waittill>(statement);
				return start + this->write(*waittill.obj) + " waittill" + this->write_event(*waittill.event, waittill.args.get());
			}
			case arc::node::stmt_waittillmatch:
			{
				const auto& waittill = get<arc::stmt_waittillmatch>(statement);
				return start + this->write(*waittill.obj) + " waittillmatch" + this->write_event(*waittill.event, waittill.args.get());
			}
			case arc::node::stmt_wait:
				return std::format("{}wait( {} );\n", start, this->write(*get<arc::stmt_wait>(statement).time));
			case arc::node::stmt_waitrealtime:
				return std::format("{}wait( {} );\n", start, this->write(*get<arc::stmt_waitrealtime>(statement).time));
			case arc::node::stmt_waittillframeend:
				return start + "waittillframeend;\n";
			case arc::node::stmt_if:
			{
				const auto& condition = get<arc::stmt_if>(statement);
				return std::format("{}if ( {} )\n{}", start, this->write(*condition.test), this->write_block(*condition.body, depth));
			}
			case arc::node::stmt_ifelse:
			{
				const auto& condition = get<arc::stmt_ifelse>(statement);
				return std::format("{0}if ( {1} )\n{2}{0}else\n{3}", start, this->write(*condition.test), this->write_block(*condition.stmt_if, depth),
					this->write_block(*condition.stmt_else, depth));
			}
			case arc::node::stmt_while:
			{
				const auto& loop = get<arc::stmt_while>(statement);
				return std::format("{}while ( {} )\n{}", start, this->write(*loop.test), this->write_block(*loop.body, depth));
			}
			case arc::node::stmt_dowhile:
			{
				const auto& loop = get<arc::stmt_dowhile>(statement);
				return std::format("{0}do\n{1}{0}while ( {2} );\n", start, this->write_block(*loop.body, depth), this->write(*loop.test));
			}
			case arc::node::stmt_for:
			{
				const auto& loop = get<arc::stmt_for>(statement);
				return std::format("{}for ( {}; {}; {} )\n{}", start, this->write_inline(loop.init.get()), this->write_test(loop.test.get()),
					this->write_inline(loop.iter.get()), this->write_block(*loop.body, depth));
			}
			case arc::node::stmt_foreach:
			{
				const auto& loop = get<arc::stmt_foreach>(statement);
				const auto key = loop.use_key ? this->write(*loop.key) + ", " : "";
				return std::format("{}foreach ( {}{} in {} )\n{}", start, key, this->write(*loop.value), this->write(*loop.container), this->write_block(*loop.body, depth));
			}
			case arc::node::stmt_switch:
			{
				const auto& choice = get<arc::stmt_switch>(statement);
				return std::format("{}switch ( {} )\n{}", start, this->write(*choice.test), this->write_block(*choice.body, depth));
			}
			case arc::node::stmt_case:
			{
				const auto& entry = get<arc::stmt_case>(statement);
				return std::format("{}case {}:\n{}", start, this->write(*entry.value), this->write_list(*entry.body, depth + 1));
			}
			case arc::node::stmt_default:
				return std::format("{}default:\n{}", start, this->write_list(*get<arc::stmt_default>(statement).body, depth + 1));
			case arc::node::stmt_break:
				return start + "break;\n";
			case arc::node::stmt_continue:
				return start + "continue;\n";
			case arc::node::stmt_return:
			{
				const auto* value = get<arc::stmt_return>(statement).value.get();
				return start + (value && value->kind() != arc::node::expr_empty ? "return " + this->write(*value) : "return") + ";\n";
			}
			default:
				this->lose(std::format("statement {}", static_cast<int>(statement.kind())));
				return "";
			}
		}
	};

	translator::translator(const script_source::library& library, std::set<const function*> functions, assets assets, std::string map_script)
		: library_(library), assets_(std::move(assets)), map_script_(std::move(map_script))
	{
		for (auto changed = true; changed;) // a function falls with the functions that it calls
		{
			changed = false;
			this->functions_.clear();
			for (auto entry = functions.begin(); entry != functions.end();)
			{
				writer writer(*this, functions, **entry);
				auto text = writer.write_function();
				if (writer.missing.empty())
				{
					writer.result.text = std::move(text);
					this->functions_.emplace(*entry++, std::move(writer.result));
					continue;
				}

				entry = functions.erase(entry);
				changed = true;
			}
		}
	}

	bool translator::contains(const function* function) const
	{
		return this->functions_.contains(function);
	}

	void translator::start(const function& caller, const call& call)
	{
		std::set<const function*> functions;
		for (const auto& entry : this->functions_ | std::views::keys)
		{
			functions.insert(entry);
		}

		writer writer(*this, functions, caller);
		this->calls_ += writer.write_statement(static_cast<const arc::expr&>(*call.node), 1);
		std::vector<std::string> texts(writer.result.texts.begin(), writer.result.texts.end());
		for (const auto& code : this->functions_ | std::views::values)
		{
			std::ranges::copy(code.texts, std::back_inserter(texts));
			this->helpers_.insert(code.helpers.begin(), code.helpers.end());
			this->models_.insert(code.models.begin(), code.models.end());
			this->effects_.insert(code.effects.begin(), code.effects.end());
			this->plays_scenes_ = this->plays_scenes_ || code.plays_scenes;
		}

		this->texts_.insert(texts.begin(), texts.end());
		constexpr auto max_number = 64;
		const auto plays_sounds = std::ranges::any_of(this->functions_ | std::views::values, &code::plays_sounds);
		for (const auto& text : plays_sounds ? texts : std::vector<std::string>{})
		{
			for (auto i = -1; i < max_number * 2; i++)
			{
				const auto alias = i < 0 ? text : std::format("{}{}{}", text, i < max_number ? "" : "_", i % max_number);
				if (const auto name = this->sounds_.contains(alias) || alias.empty() ? "" : this->assets_.sound(alias); !name.empty())
				{
					this->sounds_.emplace(alias, name);
				}
			}
		}
	}

	bool translator::starts(const std::string& scene) const
	{
		constexpr auto min_length = 4;
		return this->plays_scenes_ && std::ranges::any_of(this->texts_, [&](const std::string& text)
		{
			return text.size() >= min_length && scene.starts_with(text);
		});
	}

	std::string translator::make_start() const
	{
		std::string text = this->sounds_.empty() && !std::ranges::any_of(this->helpers_, [](const std::string& name) { return sound_helpers.contains(name); })
			? "" : "    level.bo3_sounds = [];\n";
		if (this->helpers_.contains("register_client_field") || this->helpers_.contains("set_client_field"))
		{
			text += "    level.client_fields = [];\n    level.client_field_code = [];\n";
		}

		for (const auto& [alias, name] : this->sounds_)
		{
			text += std::format("    level.bo3_sounds[{}] = {};\n", quote(alias), quote(name));
		}

		return text + this->calls_;
	}

	std::string translator::make_functions() const
	{
		std::string text;
		if (this->calls_.empty())
		{
			return text;
		}

		for (const auto& code : this->functions_ | std::views::values)
		{
			text += code.text;
		}

		for (const auto& name : this->helpers_)
		{
			const auto code = helper_code.find(name);
			text += code != helper_code.end() ? code->second : "";
		}

		return text;
	}

	bool translator::plays_scenes() const
	{
		return this->plays_scenes_;
	}

	const std::set<std::string>& translator::models() const
	{
		return this->models_;
	}

	const std::set<std::string>& translator::effects() const
	{
		return this->effects_;
	}
}
