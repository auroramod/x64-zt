#include <std_include.hpp>
#include "../include.hpp"
#include "aipaths.hpp"
#include "level.hpp"
#include "script.hpp"
#include "level/common_scripts.hpp"
#include "level/effects.hpp"
#include "level/fog.hpp"
#include "level/map_script.hpp"
#include "level/vision.hpp"

#include <iw6/assets/netconststrings.hpp>

#include <zone/final_target.hpp>

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace level
	{
		namespace
		{
			map_sources sources{};

			constexpr std::array<const char*, zonetool::iw6::NETCONSTSTRINGTYPE_ASSET_COUNT> net_const_string_tags =
			{
				"mdl", "mat", "rmb", "veh", "vfx", "loc", "snd", "snl", "shk", "mnu", "tag",
				"hic", "sic", "nps", "mic", "sel", "wep", "hnt", "anm", "fxt", "acl", "lui",
			};

			void write_text(const std::string& name, const std::string& text)
			{
				std::string converted;
				for (const auto c : text)
				{
					if (c == '\n')
					{
						converted += '\r';
					}
					converted += c;
				}

				filesystem::file file(name);
				file.open("wb");
				file.write(converted);
				file.close();
			}

			std::string find_script(const std::string& name)
			{
				const auto script = sources.scripts.find(utils::string::to_lower(name));
				return script == sources.scripts.end() ? std::string() : script->second;
			}

			std::string find_damaged_model(const std::vector<mapents::entity>& entities, const std::string& target_name)
			{
				const auto machine = std::ranges::find_if(entities, [&](const auto& entity) { return script_text::find_value(entity.values, "targetname") == target_name; });
				return machine == entities.end() ? std::string() : script_text::find_value(machine->values, "script_noteworthy");
			}

			std::string write_art(const std::string& map, const bool has_fog)
			{
				const auto fog = has_fog ? std::format("\tlevel.parse_fog_func = maps\\createart\\{}_fog::main;\n", map) : std::string();
				return std::format("main()\n{{\n\tlevel.tweakfile = 1;\n{}\tvisionsetnaked( \"{}\", 0 );\n}}\n", fog, map);
			}

			void dump_visions(const std::string& map)
			{
				if (sources.visions.empty())
				{
					return;
				}

				for (const auto& [name, source] : sources.visions)
				{
					write_text(name, convert_vision(source));
				}

				dump_neutral_tone(map);
			}

			void dump_net_const_strings(const script_assets& assets)
			{
				for (auto type = 0; type < zonetool::iw6::NETCONSTSTRINGTYPE_ASSET_COUNT; type++)
				{
					std::vector<const char*> strings;
					const auto add_strings = [&](const std::set<std::string>& names)
					{
						for (const auto& name : names)
						{
							strings.emplace_back(name.data());
						}
					};

					switch (type)
					{
					case zonetool::iw6::NETCONSTSTRINGTYPE_XMODEL:
						add_strings(assets.models);
						break;
					case zonetool::iw6::NETCONSTSTRINGTYPE_FX:
						add_strings(assets.effects);
						break;
					case zonetool::iw6::NETCONSTSTRINGTYPE_SOUNDALIAS:
						add_strings(assets.sounds);
						break;
					case zonetool::iw6::NETCONSTSTRINGTYPE_SOUNDALIAS_LOOPING:
						add_strings(assets.looping_sounds);
						break;
					case zonetool::iw6::NETCONSTSTRINGTYPE_ANIM:
						add_strings(assets.anims);
						break;
					default:
						break;
					}

					const auto name = std::format("ncs_{}_level", net_const_string_tags[type]);

					zonetool::iw6::NetConstStrings asset{};
					asset.name = name.data();
					asset.stringType = static_cast<zonetool::iw6::NetConstStringType>(type);
					asset.sourceType = zonetool::iw6::NETCONSTSTRINGSOURCE_MAP;
					asset.entryCount = static_cast<unsigned int>(strings.size());
					asset.stringList = strings.empty() ? nullptr : strings.data();
					zonetool::iw6::net_const_strings::dump(&asset);
				}
			}

			void convert_vision_and_fog(const std::string& map, const std::string& source, const find_rawfile_text& find_text)
			{
				const auto vision_name = read_vision_name(map, source);
				const auto source_vision = std::format("vision/{}.vision", vision_name);
				const auto vision = sources.visions.contains(source_vision) ? sources.visions.at(source_vision) : find_text(source_vision);
				if (vision.empty())
				{
					ZONETOOL_WARNING("vision \"%s\" is not loaded", source_vision.data());
				}

				sources.visions[std::format("vision/{}.vision", map)] = vision;
				dump_visions(map);

				auto sets = read_fog_sets(find_script(std::format("maps/createart/{}_fog.gsc", map)));
				if (sets.empty())
				{
					if (const auto exp_fog = read_exp_fog(map, source))
					{
						sets.emplace_back(*exp_fog);
					}
				}
				else if (const auto set = std::ranges::find(sets, vision_name, &fog_set::name); set != sets.end())
				{
					set->name = map;
				}

				if (sets.empty())
				{
					ZONETOOL_WARNING("map \"%s\" has no fog", map.data());
				}
				else
				{
					const auto fog = write_fog(sets);
					write_text(std::format("maps/createart/{}_fog.gsc", map), fog);
					script::dump(std::format("maps/createart/{}_fog", map), fog);
				}

				script::dump(std::format("maps/createart/{}_art", map), write_art(map, !sets.empty()));
			}
		}

		void collect_entities(const std::vector<mapents::entity>& entities)
		{
			for (const auto& entity : entities)
			{
				if (const auto type = script_text::find_value(entity.values, "destructible_type"); !type.empty())
				{
					sources.destructible_types.insert(type);
				}

				const auto target_name = script_text::find_value(entity.values, "targetname");
				const auto class_name = script_text::find_value(entity.values, "classname");
				if (class_name == "script_struct")
				{
					sources.struct_names.insert(target_name);
				}

				sources.object_names.insert({target_name, class_name});
				if (target_name == "vending_machine")
				{
					if (const auto model = find_damaged_model(entities, script_text::find_value(entity.values, "target")); !model.empty())
					{
						sources.object_models.insert(model);
					}
				}

				sources.has_pipes |= target_name == "pipe_shootable";
				if (target_name == "animated_model")
				{
					sources.animated_models.insert(utils::string::to_lower(script_text::find_value(entity.values, "model")));
					if (const auto anim = script_text::find_value(entity.values, "animation"); !anim.empty())
					{
						sources.entity_anims.insert(anim);
					}
				}
			}
		}

		void collect_glass_assets(const script_assets& assets)
		{
			sources.glass_assets.effects.insert(assets.effects.begin(), assets.effects.end());
			sources.glass_assets.sounds.insert(assets.sounds.begin(), assets.sounds.end());
		}

		bool collect_rawfile(const std::string& name, const std::string& text)
		{
			if (name.ends_with(".gsc"))
			{
				sources.scripts[utils::string::to_lower(name)] = script::strip_comments(text);
				return true;
			}

			if (name.starts_with("vision/") && name.ends_with(".vision"))
			{
				sources.visions[name] = text;
				return true;
			}

			return false;
		}

		void collect_scriptfile(const ScriptFile* asset)
		{
			const auto name = script::source_name(asset->name.get());
			try
			{
				sources.scripts.try_emplace(name, script::strip_comments(script::decompile(asset)));
			}
			catch (const std::exception& e)
			{
				ZONETOOL_WARNING("scriptfile \"%s\" is not decompiled: %s", name.data(), e.what());
			}
		}

		void finish(const std::string& map, const find_rawfile_text& find_text, const common_scripts& common)
		{
			const auto _ = gsl::finally([]
			{
				sources = {};
			});

			if (final_target::is_active())
			{
				common.dump_assets(sources.glass_assets);
			}

			const auto main_source = find_script(std::format("maps/mp/{}.gsc", map));
			if (main_source.empty())
			{
				dump_visions(map);
				return;
			}

			convert_vision_and_fog(map, find_script(std::format("maps/createart/{}_art.gsc", map)) + "\n" + main_source, find_text);

			script_assets assets;
			auto effects = read_effects(find_script(std::format("maps/mp/{}_fx.gsc", map)));
			add_global_effects(common, sources.struct_names, effects, assets);
			write_text(std::format("maps/mp/{}_fx.gsc", map), write_effects(effects));
			script::dump(std::format("maps/mp/{}_fx", map), write_effects(effects));

			const auto createfx = read_createfx(map, find_script(std::format("maps/createfx/{}_fx.gsc", map)));
			write_text(std::format("maps/createfx/{}_fx.gsc", map), write_createfx(createfx));

			const auto has_barrel_script = dump_barrels(find_script("maps/mp/_explosive_barrels.gsc"), common, assets);
			const auto has_pipe_script = sources.has_pipes && dump_pipes(common, assets);
			const auto converted_types = dump_destructibles(sources.destructible_types, common, assets);
			if (!converted_types.empty() && final_target::is_active())
			{
				dump_destructible_script(common, assets);
			}

			collect_object_assets(sources.object_names, common, assets);
			assets.models.insert(sources.object_models.begin(), sources.object_models.end());

			const auto anims = read_model_anims(sources.scripts);
			assets.anims.insert(sources.entity_anims.begin(), sources.entity_anims.end());
			for (const auto& anim : anims)
			{
				assets.anims.insert(anim.anim);
			}

			const auto main_script = convert_main(map, main_source, has_barrel_script, has_pipe_script, common, assets);
			common.dump_assets(assets);

			for (const auto& effect : effects)
			{
				assets.effects.insert(utils::string::to_lower(effect.name));
			}

			for (const auto& entity : createfx)
			{
				if (entity.kind == "LoopSound")
				{
					assets.looping_sounds.insert(script_text::unquote(script_text::find_value(entity.values, "soundalias")));
				}
			}

			script::dump(std::format("maps/mp/{}_precache", map), write_precache(map, sources, anims, converted_types));
			script::dump(std::format("maps/mp/{}", map), main_script);
			dump_net_const_strings(assets);
			aipaths::dump_empty(map);
		}
	}
}
