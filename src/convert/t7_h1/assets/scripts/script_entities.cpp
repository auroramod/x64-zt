#include <std_include.hpp>
#include "script_entities.hpp"
#include "map_events.hpp"
#include "scene_player.hpp"
#include "../mapents/entities.hpp"

#include <t7_iw7/map_common.hpp>

namespace zonetool::t7::converter::h1::scripts::script_entities
{
	namespace
	{
		using entity = iw7::map_entities::entity;

		std::string text;
		MapEnts changed_ents;

		std::string write_vector(const map_events::vec3& v)
		{
			return std::format("{:g} {:g} {:g}", v[0], v[1], v[2]);
		}

		bool is_at(const entity& ent, const map_events::vec3& place)
		{
			map_events::vec3 origin{};
			const auto* value = ent.get("origin");
			if (!value || std::sscanf(value->data(), "%f %f %f", &origin[0], &origin[1], &origin[2]) != 3)
			{
				return false;
			}

			return std::hypot(origin[0] - place[0], origin[1] - place[1], origin[2] - place[2]) < 1.0f;
		}

		void move_spawns(std::vector<entity>& entities, const std::vector<map_events::moved_spawn>& moves)
		{
			for (const auto& move : moves)
			{
				auto count = 0;
				for (auto& ent : entities)
				{
					if ((ent.is("targetname", move.targetname) || ent.is("classname", move.targetname)) && is_at(ent, move.from))
					{
						ent.set("origin", write_vector(move.to));
						ent.set("angles", write_vector(move.angles));
						count++;
					}
				}

				if (!count)
				{
					ZONETOOL_INFO("map script: no spawn \"%s\" at %s to move, BO3 finds none either", move.targetname.data(), write_vector(move.from).data());
				}
			}
		}

		std::string find_place(const map_events::timed_scene& scene)
		{
			const auto* bundle = iw7::find_asset<ScriptBundle>(ASSET_TYPE_SCRIPTBUNDLE, scene.bundle.data());
			for (const auto& entry : std::span(bundle ? bundle->kvps : nullptr, bundle && bundle->kvps ? bundle->kvpCount : 0))
			{
				const auto* key = SL_ConvertToString(entry.key);
				const auto* name = SL_ConvertToString(entry.value);
				if (key && name && *name && std::string_view(key) == "aligntarget")
				{
					return name;
				}
			}

			return scene.place;
		}

		void add_scenes(std::vector<entity>& entities, const std::vector<map_events::timed_scene>& scenes)
		{
			for (const auto& scene : scenes)
			{
				const auto name = find_place(scene);
				const auto place = std::ranges::find_if(entities, [&](const entity& ent) { return ent.is("targetname", name); });
				if (place == entities.end() || iw7::map::resolve_scriptbundle_scene(scene.bundle).empty())
				{
					ZONETOOL_WARNING("map script: scene \"%s\" at %g s is left out, its %s is missing", scene.bundle.data(), scene.time, place == entities.end() ? "place" : "bundle");
					continue;
				}

				const auto* origin = place->get("origin");
				const auto* angles = place->get("angles");
				entity result;
				result.set("classname", "scriptbundle_scene");
				result.set("scriptbundlename", scene.bundle);
				result.set("auto-run", "play");
				result.set("origin", origin ? *origin : "0 0 0");
				result.set("angles", angles ? *angles : "0 0 0");
				result.set(iw7::map::scene_time_key, std::format("{:g}", std::max(scene.time, 0.05f)));
				ZONETOOL_INFO("map script: scene \"%s\" starts at %g s", scene.bundle.data(), scene.time);
				entities.push_back(std::move(result));
			}
		}

		scene_player::start find_start(const entity& ent)
		{
			const auto* value = ent.get("spawnflags");
			const auto flags = value ? std::strtoul(value->data(), nullptr, 10) : 0;
			if ((flags & 2) || ent.is("auto-run", "play"))
			{
				return scene_player::start::plays;
			}

			return (flags & 1) || ent.is("auto-run", "init") ? scene_player::start::shown : scene_player::start::waits;
		}

		bool mark_placed_scene(entity& ent, const map_events::events& events, const translate::translator& scripts)
		{
			const auto* bundle = ent.get("scriptbundlename");
			const auto* targetname = ent.get("targetname");
			if (!bundle || !ent.is("classname", "scriptbundle_scene") || ent.get(iw7::map::scene_time_key))
			{
				return false;
			}

			const auto scene = scene_player::read(*bundle);
			const auto start = find_start(ent);
			const auto is_started = scripts.starts(*bundle) || (targetname && scripts.starts(*targetname));
			const auto is_timed = std::ranges::contains(events.scenes, *bundle, &map_events::timed_scene::bundle);
			if (scene.objects.empty() || !(is_started || (!is_timed && scene_player::is_needed(scene, start))))
			{
				return false;
			}

			ent.set(mapents::scripted_scene_key, std::to_string(static_cast<int>(start)));
			ent.set("auto-run", "play");
			return true;
		}

		void mark_scenes(std::vector<entity>& entities, const map_source& source)
		{
			const auto& scripts = map_events::translated(source);
			std::set<std::string> known;
			std::vector<std::string> wanted = scene_player::bundles(source, [&](const std::string& bundle) { return scripts.starts(bundle); });
			for (auto& ent : entities)
			{
				if (mark_placed_scene(ent, map_events::get(source), scripts))
				{
					known.insert(*ent.get("scriptbundlename"));
					wanted.push_back(scene_player::read(*ent.get("scriptbundlename")).next);
				}
			}

			const auto placed = known.size();
			while (!wanted.empty())
			{
				const auto bundle = std::move(wanted.back());
				wanted.pop_back();
				const auto scene = scene_player::read(bundle);
				if (scene.objects.empty() || !known.insert(bundle).second)
				{
					continue;
				}

				wanted.push_back(scene.next);
				entities.push_back({{{"classname", "scriptbundle_scene"}, {"scriptbundlename", bundle}, {"auto-run", "play"}, {mapents::scripted_scene_key, mapents::unplaced_scene}}});
			}

			if (!known.empty())
			{
				ZONETOOL_INFO("map script: %zu scenes play like in BO3, %zu of them have their place from a script", known.size(), known.size() - placed);
			}
		}
	}

	void apply(map_source& source)
	{
		const auto& events = map_events::get(source);
		if (!source.map_ents || !source.map_ents->entityString)
		{
			return;
		}

		const std::string old_text(source.map_ents->entityString, strnlen(source.map_ents->entityString, source.map_ents->numEntityChars));
		auto entities = iw7::map_entities::parse(old_text);
		move_spawns(entities, events.moved_spawns);
		add_scenes(entities, events.scenes);
		mark_scenes(entities, source);

		text = iw7::map_entities::write(entities);
		changed_ents = *source.map_ents;
		changed_ents.entityString = text.data();
		changed_ents.numEntityChars = static_cast<decltype(changed_ents.numEntityChars)>(text.size() + 1);
		source.map_ents = &changed_ents;
	}

	void clear()
	{
		text.clear();
		changed_ents = {};
	}
}
