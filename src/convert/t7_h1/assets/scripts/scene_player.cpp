#include <std_include.hpp>
#include "scene_player.hpp"
#include "map_events.hpp"
#include "../mapents.hpp"
#include "../xanim.hpp"
#include "../xmodel.hpp"
#include "../mapents/entities.hpp"

#include <t7_iw7/assets/xanim.hpp>

namespace zonetool::t7::converter::h1::scripts::scene_player
{
	namespace
	{
		using entity = iw7::map_entities::entity;

		constexpr auto script_functions = R"(
add_scene( bundle, loops )
{
    if ( !isdefined( level.scene_defs ) )
        level.scene_defs = [];

    def = spawnstruct();
    def.loops = loops;
    def.has_init = 0;
    def.objects = [];
    level.scene_defs[bundle] = def;
    return def;
}

add_scene_object( def, name, model )
{
    object = spawnstruct();
    object.name = name;
    object.model = model;
    object.main_min = 0;
    object.main_max = 0;
    object.init_min = 0;
    object.init_max = 0;
    object.align = "";
    object.damage = "";
    object.first_frame = 0;
    object.spawns_early = 0;
    object.takes_damage = 0;
    object.deletes_at_end = 0;
    def.objects[def.objects.size] = object;
    return object;
}

add_scene_anim( name, seconds, moves, loops )
{
    if ( !isdefined( level.scene_anims ) )
        level.scene_anims = [];

    level.scene_anims[name] = spawnstruct();
    level.scene_anims[name].seconds = seconds;
    level.scene_anims[name].moves = moves;
    level.scene_anims[name].loops = loops;
}

place_scene( bundle, targetname, origin, angles, start, multiple )
{
    root = spawnstruct();
    root.scriptbundlename = bundle;
    root.origin = origin;
    root.angles = angles;
    root.scene_start = start;

    if ( targetname != "" )
        root.targetname = targetname;

    if ( multiple )
        root.script_play_multiple = 1;

    level.scene_roots[level.scene_roots.size] = root;
}

start_scenes()
{
    wait( 0.05 );
    wait( 0.05 );
    level.scenes_ready = 1;

    foreach ( root in level.scene_roots )
    {
        if ( root.scene_start == 2 )
            root thread scene_play();
        else if ( root.scene_start == 1 )
            root thread scene_init();
    }
}

find_scenes( value, key )
{
    result = [];

    foreach ( root in level.scene_roots )
    {
        name = root.targetname;

        if ( key == "scriptbundlename" )
            name = root.scriptbundlename;

        if ( isdefined( name ) && name == value )
            result[result.size] = root;
    }

    return result;
}

find_structs( value, key )
{
    if ( !isdefined( key ) )
        key = "targetname";

    result = find_scenes( value, key );

    if ( result.size == 0 && key != "scriptbundlename" )
        result = common_scripts\utility::getstructarray( value, key );

    return result;
}

find_struct( value, key )
{
    found = find_structs( value, key );

    if ( found.size > 0 )
        return found[0];

    return undefined;
}

add_scene_func( bundle, func, state, first, second, third )
{
    if ( !isdefined( state ) )
        state = "play";

    if ( !isdefined( level.scene_funcs ) )
        level.scene_funcs = [];

    entry = spawnstruct();
    entry.func = func;
    entry.first = first;
    entry.second = second;
    entry.third = third;
    key = bundle + " " + state;

    if ( !isdefined( level.scene_funcs[key] ) )
        level.scene_funcs[key] = [];

    foreach ( other in level.scene_funcs[key] )
    {
        if ( other.func == func )
            return;
    }

    level.scene_funcs[key][level.scene_funcs[key].size] = entry;
}

call_scene_funcs( state )
{
    key = self.bundle + " " + state;

    if ( !isdefined( level.scene_funcs ) || !isdefined( level.scene_funcs[key] ) )
        return;

    ents = self scene_ents();

    foreach ( entry in level.scene_funcs[key] )
    {
        if ( isdefined( entry.third ) )
            self.root thread [[ entry.func ]]( ents, entry.first, entry.second, entry.third );
        else if ( isdefined( entry.second ) )
            self.root thread [[ entry.func ]]( ents, entry.first, entry.second );
        else if ( isdefined( entry.first ) )
            self.root thread [[ entry.func ]]( ents, entry.first );
        else
            self.root thread [[ entry.func ]]( ents );
    }
}

scene_ents()
{
    ents = [];

    foreach ( object in self.objects )
    {
        if ( isdefined( object.model ) )
            ents[object.def.name] = object.model;
    }

    return ents;
}

find_scene_target( first, second, third )
{
    target = spawnstruct();
    target.roots = [];

    if ( self != level )
    {
        target.roots[0] = self;
        target.bundle = second;
        target.ents = first;

        if ( isdefined( first ) && isstring( first ) )
        {
            target.bundle = first;
            target.ents = second;
        }

        return target;
    }

    if ( isdefined( second ) && isstring( second ) )
    {
        target.roots = find_scenes( first, second );
        target.ents = third;
        return target;
    }

    target.ents = second;
    target.roots = find_scenes( first, "targetname" );

    if ( target.roots.size == 0 )
    {
        target.bundle = first;
        target.roots = find_scenes( first, "scriptbundlename" );
    }

    if ( target.roots.size == 0 )
    {
        root = spawnstruct();
        root.origin = ( 0, 0, 0 );
        root.angles = ( 0, 0, 0 );
        target.roots[0] = root;
    }

    return target;
}

scene_init( first, second, third, test )
{
    target = self find_scene_target( first, second, third );

    foreach ( root in target.roots )
    {
        scene = root get_scene( target.bundle, target.ents );

        if ( isdefined( scene ) )
            scene thread init_scene();
    }
}

scene_play( first, second, third, test, state, mode )
{
    target = self find_scene_target( first, second, third );
    tracker = spawnstruct();
    tracker.left = target.roots.size;

    foreach ( root in target.roots )
        root thread play_scene_at( tracker, target.bundle, target.ents );

    while ( tracker.left > 0 )
        tracker waittill( "scene_done" );
}

play_scene_at( tracker, bundle, ents )
{
    own = isdefined( self.scriptbundlename ) && ( !isdefined( bundle ) || self.scriptbundlename == bundle );

    if ( !isdefined( bundle ) )
        bundle = self.scriptbundlename;

    multiple = isdefined( self.script_play_multiple ) && self.script_play_multiple;

    if ( own && !multiple && isdefined( self.scene_played ) && self.scene_played )
    {
        while ( isdefined( self.scenes ) && isdefined( self.scenes[bundle] ) )
            wait( 0.05 );
    }
    else
    {
        if ( own )
            self.scene_played = 1;

        scene = self get_scene( bundle, ents );

        if ( isdefined( scene ) )
        {
            scene thread run_scene();
            scene waittill( "scene_done" );

            if ( own && scene.def.loops )
                self.scene_played = 0;
        }
    }

    waittillframeend;
    tracker.left--;
    tracker notify( "scene_done" );
}

get_scene( bundle, ents )
{
    while ( !isdefined( level.scenes_ready ) )
        wait( 0.05 );

    if ( !isdefined( bundle ) )
        bundle = self.scriptbundlename;

    if ( !isdefined( bundle ) || !isdefined( level.scene_defs[bundle] ) )
        return undefined;

    if ( !isdefined( self.scenes ) )
        self.scenes = [];

    if ( !isdefined( self.scenes[bundle] ) )
    {
        scene = spawnstruct();
        scene.root = self;
        scene.bundle = bundle;
        scene.def = level.scene_defs[bundle];
        scene.objects = [];

        foreach ( def in scene.def.objects )
        {
            object = spawnstruct();
            object.def = def;
            object.scene = scene;
            object.state = 0;

            if ( isdefined( self.scene_models ) && isdefined( self.scene_models[bundle + " " + def.name] ) )
                object.model = self.scene_models[bundle + " " + def.name];

            scene.objects[scene.objects.size] = object;
        }

        self.scenes[bundle] = scene;
        self set_scene_active( bundle, 1 );
    }

    scene = self.scenes[bundle];

    foreach ( object in scene.objects )
    {
        if ( isdefined( ents ) && isarray( ents ) && isdefined( ents[object.def.name] ) )
            object.model = ents[object.def.name];
    }

    return scene;
}

set_scene_active( bundle, active )
{
    roots = [];

    if ( isdefined( level.active_scenes[bundle] ) )
    {
        foreach ( root in level.active_scenes[bundle] )
        {
            if ( root != self )
                roots[roots.size] = root;
        }
    }

    if ( active )
        roots[roots.size] = self;

    if ( roots.size == 0 )
        roots = undefined;

    level.active_scenes[bundle] = roots;
}

init_scene()
{
    self notify( "scene_state" );

    foreach ( object in self.objects )
        object thread init_scene_object();
}

run_scene()
{
    self notify( "scene_state" );
    self endon( "scene_state" );

    foreach ( object in self.objects )
        object thread play_scene_object();

    self wait_for_objects( 1 );
    self call_scene_funcs( "play" );
    self wait_for_objects( 2 );
    self notify( "scene_done" );
    self call_scene_funcs( "done" );
    self wait_for_objects( 3 );

    if ( self.def.loops && self.def.has_init )
    {
        self thread init_scene();
        return;
    }

    if ( self.def.loops )
    {
        wait( 0.05 );
        self thread run_scene();
        return;
    }

    ents = self scene_ents();
    self.root.scenes[self.bundle] = undefined;
    self.root set_scene_active( self.bundle, 0 );

    if ( isdefined( self.def.next ) && self.def.next_waits )
        self.root thread scene_init( self.def.next, ents );
    else if ( isdefined( self.def.next ) )
        self.root thread scene_play( self.def.next, ents );
}

wait_for_objects( state )
{
    for (;;)
    {
        left = 0;

        foreach ( object in self.objects )
        {
            if ( object.state < state )
                left++;
        }

        if ( left == 0 )
            return;

        wait( 0.05 );
    }
}

init_scene_object()
{
    self notify( "new_state" );
    self endon( "new_state" );
    self.state = 1;
    waittillframeend;

    if ( self.def.spawns_early )
        self spawn_scene_model();

    if ( self.def.first_frame && isdefined( self.def.main ) )
        self show_first_frame();
    else
    {
        if ( isdefined( self.def.idle_model ) && isdefined( self.model ) )
            self.model setmodel( self.def.idle_model );

        if ( isdefined( self.def.init ) )
            self play_scene_anim( self.def.init, self.def.init_min, self.def.init_max );

        if ( isdefined( self.def.init_loop ) )
            self play_scene_anim( self.def.init_loop, self.def.init_min, self.def.init_max );
    }
}

play_scene_object()
{
    self.state = 0;
    self notify( "new_state" );
    self endon( "new_state" );
    waittillframeend;

    if ( isdefined( self.def.main ) )
    {
        self spawn_scene_model();
        self.state = 1;
        self play_scene_anim( self.def.main, self.def.main_min, self.def.main_max );
    }

    self.state = 2;

    if ( isdefined( self.def.end ) )
        self play_scene_anim( self.def.end, 0, 0 );

    if ( isdefined( self.def.end_loop ) )
        self play_scene_anim( self.def.end_loop, 0, 0 );

    if ( self.def.deletes_at_end && isdefined( self.model ) )
        self.model delete();

    self.state = 3;
}

find_scene_place()
{
    if ( isdefined( self.def.place ) )
        return self.def.place;

    foreach ( object in self.scene.objects )
    {
        if ( self.def.align != "" && object.def.name == self.def.align && isdefined( object.model ) )
            return object.model;
    }

    return self.scene.root;
}

spawn_scene_model()
{
    if ( isdefined( self.model ) )
        return;

    place = self find_scene_place();
    model = spawn( "script_model", place.origin );
    model.angles = ( 0, 0, 0 );

    if ( isdefined( place.angles ) )
        model.angles = place.angles;

    model setmodel( self.def.model );
    model.targetname = self.def.name;
    model.scene_parts = spawnstruct();
    model.scene_parts.ents = [];
    model show_submodels();
    model thread remove_scene_parts();

    if ( isdefined( model.submodels ) )
        model.scene_parts.ents = model.submodels;

    if ( self.def.takes_damage || self.def.damage != "" )
    {
        model setcandamage( 1 );
        model.health = 1000000;
    }
    else
        model notsolid();

    self.model = model;

    if ( !isdefined( self.scene.root.scene_models ) )
        self.scene.root.scene_models = [];

    self.scene.root.scene_models[self.scene.bundle + " " + self.def.name] = model;

    if ( self.def.damage != "" )
        self thread wait_for_scene_damage( model );
}

remove_scene_parts()
{
    parts = self.scene_parts;
    self waittill( "death" );

    foreach ( ent in parts.ents )
    {
        if ( isdefined( ent ) )
            ent delete();
    }
}

wait_for_scene_damage( model )
{
    model endon( "death" );

    for (;;)
    {
        model waittill( "damage", amount, attacker, direction, point, type );

        if ( self.state != 1 || !isdefined( type ) || !issubstr( self.def.damage, damage_name( type ) ) )
            continue;

        self.scene thread run_scene();
    }
}

damage_name( type )
{
    switch ( type )
    {
        case "MOD_PISTOL_BULLET":
        case "MOD_RIFLE_BULLET":
            return "bullet";
        case "MOD_EXPLOSIVE":
        case "MOD_GRENADE":
        case "MOD_GRENADE_SPLASH":
            return "explosive";
        case "MOD_PROJECTILE":
        case "MOD_PROJECTILE_SPLASH":
            return "projectile";
        case "MOD_MELEE":
            return "melee";
    }

    return "all";
}

show_first_frame()
{
    self spawn_scene_model();
    model = self.model;
    model notify( "scene_state" );
    model.script_noteworthy = self.def.main;
    model scriptmodelclearanim();
    model scriptmodelplayanim( self.def.main );
    model scriptmodelpauseanim( 1 );
}

play_scene_anim( name, delay_min, delay_max )
{
    self spawn_scene_model();
    delay = delay_min;

    if ( delay_max > delay_min )
        delay = randomfloatrange( delay_min, delay_max );

    if ( delay > 0 )
        wait( delay );

    if ( !isdefined( self.model ) )
        return;

    model = self.model;
    place = self find_scene_place();
    data = level.scene_anims[name];

    if ( isdefined( self.def.idle_model ) && !data.loops )
        model setmodel( self.def.model );

    model notify( "scene_state" );
    model.script_noteworthy = name;
    model scriptmodelclearanim();

    if ( place != model )
    {
        model.origin = place.origin;

        if ( isdefined( place.angles ) )
            model.angles = place.angles;
    }

    if ( data.moves )
        model scriptmodelplayanimdeltamotion( name );
    else
        model scriptmodelplayanim( name );

    model thread play_scene_sounds();
    model thread play_scene_effects();

    if ( data.loops )
        self waittill( "new_state" );

    wait( max( 0.05, data.seconds ) );
}
)";

		scene_object read_object(const ScriptBundleObject& source, bool& disabled)
		{
			scene_object object{};
			const std::unordered_map<std::string_view, XAnimParts**> anims{{"mainanim", &object.main}, {"initanim", &object.init}, {"initanimloop", &object.init_loop},
				{"endanim", &object.end}, {"endanimloop", &object.end_loop}};
			const std::unordered_map<std::string_view, float*> delays{{"maindelaymin", &object.main_delay[0]}, {"maindelaymax", &object.main_delay[1]},
				{"initdelaymin", &object.init_delay[0]}, {"initdelaymax", &object.init_delay[1]}};
			const std::unordered_map<std::string_view, bool*> flags{{"firstframe", &object.first_frame}, {"spawnoninit", &object.spawns_early},
				{"takedamage", &object.takes_damage}, {"deletewhenfinished", &object.deletes_at_end}, {"disabled", &disabled}};
			for (const auto& entry : std::span(source.kvps, source.kvps ? source.kvpCount : 0))
			{
				const auto* key = SL_ConvertToString(entry.key);
				const auto* text = SL_ConvertToString(entry.value);
				const std::string value = text ? text : "";
				if (!key)
				{
					continue;
				}

				if (const auto anim = anims.find(key); anim != anims.end())
				{
					const auto is_anim = entry.type == SCRIPTBUNDLE_VALUE_XANIM || entry.type == SCRIPTBUNDLE_VALUE_XANIM_2;
					*anim->second = is_anim && entry.asset.anim ? entry.asset.anim : iw7::find_asset<XAnimParts>(ASSET_TYPE_XANIMPARTS, value.data());
				}
				else if (const auto delay = delays.find(key); delay != delays.end())
				{
					*delay->second = std::strtof(value.data(), nullptr);
				}
				else if (const auto flag = flags.find(key); flag != flags.end())
				{
					*flag->second = std::atoi(value.data()) != 0;
				}
				else if (std::strcmp(key, "model") == 0)
				{
					object.model = entry.type == SCRIPTBUNDLE_VALUE_XMODEL && entry.asset.model ? entry.asset.model : iw7::find_asset<XModel>(ASSET_TYPE_XMODEL, value.data());
				}
				else if (std::strcmp(key, "name") == 0)
				{
					object.name = value;
				}
				else if (std::strcmp(key, "aligntarget") == 0)
				{
					object.align = value;
				}
				else if (std::string_view(key).starts_with("runsceneondmg") && value != "none")
				{
					object.damage += value + (value.empty() ? "" : " ");
				}
			}

			return object;
		}

		bool has_init_state(const scene_object& object)
		{
			return object.spawns_early || object.first_frame || object.init || object.init_loop;
		}

		std::vector<XAnimParts*> animations(const scene_object& object)
		{
			std::vector<XAnimParts*> result;
			for (auto* anim : {object.main, object.init, object.init_loop, object.end, object.end_loop})
			{
				if (anim && anim->name && !std::ranges::contains(result, anim))
				{
					result.push_back(anim);
				}
			}

			return result;
		}

		std::string use_anim(const XAnimParts* anim)
		{
			return anim && anim->name ? xanim::use(anim, anim->bLoop) : "";
		}

		std::string make_vector(const entity& ent, const char* key)
		{
			float value[3]{};
			if (const auto* text = ent.get(key))
			{
				std::sscanf(text->data(), "%f %f %f", &value[0], &value[1], &value[2]);
			}

			return std::format("( {:.3f}, {:.3f}, {:.3f} )", value[0], value[1], value[2]);
		}

		std::string make_place(const scene& scene, const scene_object& object, const std::vector<entity>& entities)
		{
			if (object.align.empty() || std::ranges::contains(scene.objects, object.align, &scene_object::name))
			{
				return object.align.empty() ? "" : std::format("    object.align = \"{}\";\n", object.align);
			}

			const auto place = std::ranges::find_if(entities, [&](const entity& ent) { return ent.is("targetname", object.align); });
			if (place == entities.end())
			{
				ZONETOOL_WARNING("map script: scene object \"%s\" has no place \"%s\", it stays at its scene", object.name.data(), object.align.data());
				return "";
			}

			return std::format("    object.place = spawnstruct();\n    object.place.origin = {};\n    object.place.angles = {};\n", make_vector(*place, "origin"), make_vector(*place, "angles"));
		}

		std::string make_object(const scene& scene, const scene_object& object, const std::vector<entity>& entities, std::map<std::string, std::string>& anims)
		{
			const auto model = xmodel::use(object.model);
			if (model.empty())
			{
				ZONETOOL_WARNING("map script: scene model \"%s\" is left out, it did not convert", object.model->name);
				return "";
			}

			auto text = std::format("    object = add_scene_object( scene, \"{}\", \"{}\" );\n", object.name, model);
			for (const auto* anim : animations(object))
			{
				if (const auto name = use_anim(anim); !name.empty())
				{
					anims[name] = std::format("    add_scene_anim( \"{}\", {:.3f}, {}, {} );\n", name, static_cast<float>(anim->numframes) / anim->framerate,
						iw7::xanim::has_root_motion(anim) ? 1 : 0, anim->bLoop ? 1 : 0);
				}
			}

			const auto add_anim = [&](const char* field, const XAnimParts* anim)
			{
				const auto name = use_anim(anim);
				text += name.empty() ? "" : std::format("    object.{} = \"{}\";\n", field, name);
				if (name.empty() && anim)
				{
					ZONETOOL_WARNING("map script: animation \"%s\" of scene model \"%s\" is left out, it did not convert", anim->name, object.model->name);
				}
			};
			const auto is_idle = [](const XAnimParts* anim) { return !anim || anim->bLoop; };
			if (object.main && !object.main->bLoop && (object.init || object.init_loop) && is_idle(object.init) && is_idle(object.init_loop))
			{
				if (const auto idle = xmodel::use_idle(object.model); !idle.empty())
				{
					text += std::format("    precachemodel( \"{0}\" );\n    object.idle_model = \"{0}\";\n", idle);
				}
			}

			add_anim("main", object.main);
			add_anim("init", object.init);
			add_anim("init_loop", object.init_loop);
			add_anim("end", object.end);
			add_anim("end_loop", object.end_loop);

			const auto add_number = [&](const char* field, const float value)
			{
				text += value > 0.0f ? std::format("    object.{} = {:g};\n", field, value) : "";
			};
			add_number("main_min", object.main_delay[0]);
			add_number("main_max", object.main_delay[1]);
			add_number("init_min", object.init_delay[0]);
			add_number("init_max", object.init_delay[1]);
			add_number("first_frame", object.first_frame);
			add_number("spawns_early", object.spawns_early);
			add_number("takes_damage", object.takes_damage);
			add_number("deletes_at_end", object.deletes_at_end);
			text += object.damage.empty() ? "" : std::format("    object.damage = \"{}\";\n", object.damage);
			return std::format("    precachemodel( \"{}\" );\n", model) + text + make_place(scene, object, entities);
		}

		std::string make_scene(const std::string& bundle, const std::vector<entity>& entities, std::map<std::string, std::string>& anims)
		{
			const auto scene = read(bundle);
			auto text = std::format("    scene = add_scene( \"{}\", {} );\n", bundle, scene.loops ? 1 : 0);
			text += std::ranges::any_of(scene.objects, has_init_state) ? "    scene.has_init = 1;\n" : "";
			text += scene.next.empty() ? "" : std::format("    scene.next = \"{}\";\n    scene.next_waits = {};\n", scene.next, scene.next_waits ? 1 : 0);
			for (const auto& object : scene.objects)
			{
				text += make_object(scene, object, entities, anims);
			}

			return text;
		}
	}

	scene read(const std::string& bundle)
	{
		scene result{};
		const auto* asset = iw7::find_asset<ScriptBundle>(ASSET_TYPE_SCRIPTBUNDLE, bundle.data());
		for (const auto& entry : std::span(asset ? asset->kvps : nullptr, asset && asset->kvps ? asset->kvpCount : 0))
		{
			const auto* key = SL_ConvertToString(entry.key);
			const auto* text = SL_ConvertToString(entry.value);
			const std::string value = text ? text : "";
			if (key && std::strcmp(key, "looping") == 0)
			{
				result.loops = std::atoi(value.data()) != 0;
			}
			else if (key && std::strcmp(key, "nextscenebundle") == 0)
			{
				result.next = value;
			}
			else if (key && std::strcmp(key, "nextscenemode") == 0)
			{
				result.next_waits = value == "init";
			}
		}

		for (const auto& source : std::span(asset ? asset->objects : nullptr, asset && asset->objects ? asset->objectCount : 0))
		{
			auto disabled = false;
			auto object = read_object(source, disabled);
			if (!disabled && object.model && object.model->name && (object.main || has_init_state(object)))
			{
				result.objects.push_back(std::move(object));
			}
		}

		return result;
	}

	std::vector<std::string> bundles(const map_source& source, const std::function<bool(const std::string&)>& matches)
	{
		std::vector<std::string> result;
		for (const auto& [type, header] : source.others)
		{
			const auto* asset = type == ASSET_TYPE_SCRIPTBUNDLE ? static_cast<const ScriptBundle*>(header) : nullptr;
			if (asset && asset->name && asset->objectCount && matches(asset->name))
			{
				result.push_back(asset->name);
			}
		}

		return result;
	}

	bool is_needed(const scene& scene, const start start)
	{
		if (start == start::shown)
		{
			return true;
		}

		return start == start::plays && std::ranges::any_of(scene.objects, [&](const scene_object& object)
		{
			return object.main && !object.main->bLoop && (scene.loops || object.end || object.end_loop || object.deletes_at_end || !scene.next.empty());
		});
	}

	std::vector<iw7::map::scene_spawn> spawns(const entity& ent)
	{
		const auto* bundle = ent.get("scriptbundlename");
		if (!bundle || !ent.get(mapents::scripted_scene_key))
		{
			return iw7::map::auto_run_scene(ent);
		}

		std::vector<iw7::map::scene_spawn> result;
		for (const auto& object : read(*bundle).objects)
		{
			for (auto* anim : animations(object))
			{
				result.push_back({.model = object.model, .anim = anim, .delay_min = object.main_delay[0], .delay_max = object.main_delay[1], .name = object.name});
			}
		}

		return result;
	}

	std::string make(const map_source& source)
	{
		std::string scenes;
		std::string places;
		std::map<std::string, std::string> anims;
		std::set<std::string> seen;
		const auto entities = mapents::read_source(source);
		for (const auto& ent : entities)
		{
			const auto* kind = ent.get(mapents::scripted_scene_key);
			if (!kind)
			{
				continue;
			}

			const auto& bundle = *ent.get("scriptbundlename");
			if (seen.insert(bundle).second)
			{
				scenes += make_scene(bundle, entities, anims);
			}

			if (*kind != mapents::unplaced_scene)
			{
				places += std::format("    place_scene( \"{}\", \"{}\", {}, {}, {}, {} );\n", bundle, ent.get("targetname") ? *ent.get("targetname") : "", make_vector(ent, "origin"),
					make_vector(ent, "angles"), *kind, ent.is("script_play_multiple", "1") ? 1 : 0);
			}
		}

		std::string text = "    level.active_scenes = [];\n    level.scene_roots = [];\n    level.scene_defs = [];\n    level.scene_anims = [];\n" + scenes;
		for (const auto& line : anims | std::views::values)
		{
			text += line;
		}

		return seen.empty() && !map_events::translated(source).plays_scenes() ? "" : text + places + "    level thread start_scenes();\n";
	}

	std::string functions()
	{
		return script_functions;
	}
}
