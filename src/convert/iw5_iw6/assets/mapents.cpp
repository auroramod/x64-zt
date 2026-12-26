#include <std_include.hpp>
#include "../include.hpp"
#include "level.hpp"
#include "level/script_text.hpp"
#include "mapents.hpp"
#include "script.hpp"

#include <iw6/assets/mapents.hpp>

#include <utils/string.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace mapents
	{
		namespace
		{
			std::vector<entity> parse_entities(const std::string& name, const std::string& text)
			{
				static const std::regex pair_expr(R"re(^\s*(?:0\s+)?"([^"]*)"\s+"([^"]*)")re");

				std::vector<entity> entities;
				auto dropped = 0u;
				for (const auto& line : utils::string::split(text, '\n'))
				{
					std::smatch match;
					if (line.starts_with('{'))
					{
						entities.emplace_back();
					}
					else if (line.starts_with("//"))
					{
						dropped++;
					}
					else if (!entities.empty() && std::regex_search(line, match, pair_expr))
					{
						entities.back().values.emplace_back(match[1].str(), match[2].str());
					}
				}

				if (dropped)
				{
					ZONETOOL_WARNING("map_ents \"%s\": %u keys without a name are dropped", name.data(), dropped);
				}

				return entities;
			}

			void convert_turrets(const std::string& name, std::vector<entity>& entities)
			{
				for (auto& ent : entities)
				{
					for (auto& [key, value] : ent.values)
					{
						if (key == "classname" && value == "misc_turret")
						{
							ZONETOOL_WARNING("map_ents \"%s\": turret \"%s\" is a script_model, its weapon is not converted", name.data(), script_text::find_value(ent.values, "weaponinfo").data());
							value = "script_model"; // G_SpawnTurret errors without the weapon (0x1403E4600)
						}
					}
				}
			}

			void convert_destructibles(std::vector<entity>& entities)
			{
				for (auto& ent : entities)
				{
					std::ranges::replace(ent.values, std::pair("targetname"s, "destructible"s), std::pair("targetname"s, "destructible_vehicle"s)); // iw3 name
				}
			}

			std::string write_entities(const std::vector<entity>& entities)
			{
				std::string text;
				for (const auto& ent : entities)
				{
					text += "{\n";
					for (const auto& [key, value] : ent.values)
					{
						const auto id = script::token_id(key);
						text += id ? std::format("{} \"{}\"\n", id, value) : std::format("0 \"{}\" \"{}\"\n", key, value);
					}

					text += "}\n";
				}

				return text;
			}

			void make_spawn_list(const std::vector<entity>& entities, zonetool::iw6::SpawnPointRecordList& list, utils::memory::allocator& mem)
			{
				std::vector<zonetool::iw6::SpawnPointEntityRecord> spawns;
				for (const auto& ent : entities)
				{
					const auto classname = script_text::find_value(ent.values, "classname");
					if (classname.find("mp_") == std::string::npos || classname.find("_spawn") == std::string::npos)
					{
						continue;
					}

					zonetool::iw6::SpawnPointEntityRecord spawn{};
					spawn.index = static_cast<unsigned short>(spawns.size());
					spawn.name = SL_GetString(classname.data());
					spawn.target = SL_GetString(script_text::find_value(ent.values, "target").data());
					spawn.script_noteworthy = SL_GetString(script_text::find_value(ent.values, "script_noteworthy").data());
					std::sscanf(script_text::find_value(ent.values, "origin").data(), "%f %f %f", &spawn.origin[0], &spawn.origin[1], &spawn.origin[2]);
					std::sscanf(script_text::find_value(ent.values, "angles").data(), "%f %f %f", &spawn.angles[0], &spawn.angles[1], &spawn.angles[2]);
					spawns.emplace_back(spawn);
				}

				list.spawnsCount = static_cast<unsigned short>(spawns.size());
				list.spawns = mem.allocate_array<zonetool::iw6::SpawnPointEntityRecord>(spawns.size());
				std::memcpy(list.spawns, spawns.data(), spawns.size() * sizeof(zonetool::iw6::SpawnPointEntityRecord));
			}
		}

		zonetool::iw6::MapEnts* GenerateIW6MapEnts(MapEnts* asset, utils::memory::allocator& mem)
		{
			// allocate IW6 MapEnts structure
			const auto iw6_asset = mem.allocate<zonetool::iw6::MapEnts>();

			iw6_asset->name = asset->name.get();

			std::string source{asset->entityString.get(), static_cast<std::size_t>(asset->numEntityChars)};
			if (current_source_game() == source_game::iw5)
			{
				source = convert_mapents_ids(source);
			}

			auto entities = parse_entities(iw6_asset->name, source);
			convert_turrets(iw6_asset->name, entities);
			if (current_source_game() == source_game::iw3)
			{
				convert_destructibles(entities);
			}

			level::collect_entities(entities);

			const auto text = write_entities(entities);
			iw6_asset->entityString = mem.duplicate_string(text);
			iw6_asset->numEntityChars = static_cast<int>(text.size() + 1);

			iw6_asset->trigger.count = asset->trigger.count;
			iw6_asset->trigger.models = reinterpret_cast<zonetool::iw6::TriggerModel*>(native(asset->trigger.models));
			iw6_asset->trigger.hullCount = asset->trigger.hullCount;
			iw6_asset->trigger.hulls = reinterpret_cast<zonetool::iw6::TriggerHull*>(native(asset->trigger.hulls));
			iw6_asset->trigger.slabCount = asset->trigger.slabCount;
			iw6_asset->trigger.slabs = reinterpret_cast<zonetool::iw6::TriggerSlab*>(native(asset->trigger.slabs));

			iw6_asset->clientTrigger.trigger.count = asset->clientTrigger.trigger.count;
			iw6_asset->clientTrigger.trigger.models = reinterpret_cast<zonetool::iw6::TriggerModel*>(native(asset->clientTrigger.trigger.models));
			iw6_asset->clientTrigger.trigger.hullCount = asset->clientTrigger.trigger.hullCount;
			iw6_asset->clientTrigger.trigger.hulls = reinterpret_cast<zonetool::iw6::TriggerHull*>(native(asset->clientTrigger.trigger.hulls));
			iw6_asset->clientTrigger.trigger.slabCount = asset->clientTrigger.trigger.slabCount;
			iw6_asset->clientTrigger.trigger.slabs = reinterpret_cast<zonetool::iw6::TriggerSlab*>(native(asset->clientTrigger.trigger.slabs));
			iw6_asset->clientTrigger.numClientTriggerNodes = asset->clientTrigger.numClientTriggerNodes;
			iw6_asset->clientTrigger.clientTriggerAabbTree = reinterpret_cast<zonetool::iw6::ClientTriggerAabbNode*>(native(asset->clientTrigger.clientTriggerAabbTree));
			iw6_asset->clientTrigger.triggerStringLength = asset->clientTrigger.triggerStringLength;
			iw6_asset->clientTrigger.triggerString = asset->clientTrigger.triggerString;
			iw6_asset->clientTrigger.visionSetTriggers = mem.allocate_array<short>(asset->clientTrigger.trigger.count); // todo?
			iw6_asset->clientTrigger.triggerType = mem.allocate_array<char>(asset->clientTrigger.trigger.count);
			for (auto i = 0u; i < asset->clientTrigger.trigger.count; i++)
			{
				iw6_asset->clientTrigger.triggerType[i] = asset->clientTrigger.triggerType[i]; // convert?
			}
			iw6_asset->clientTrigger.origins = reinterpret_cast<float(*)[3]>(native(asset->clientTrigger.origins));
			iw6_asset->clientTrigger.scriptDelay = asset->clientTrigger.scriptDelay;
			iw6_asset->clientTrigger.audioTriggers = mem.allocate_array<short>(asset->clientTrigger.trigger.count);
			iw6_asset->clientTrigger.blendLookup = mem.allocate_array<short>(asset->clientTrigger.trigger.count); // todo?
			iw6_asset->clientTrigger.npcTriggers = mem.allocate_array<short>(asset->clientTrigger.trigger.count); // todo?

			iw6_asset->clientTriggerBlend.numClientTriggerBlendNodes = 0;
			iw6_asset->clientTriggerBlend.blendNodes = nullptr;

			make_spawn_list(entities, iw6_asset->spawnList, mem);

			iw6_asset->splineList.splineCount = 0;
			iw6_asset->splineList.splines = nullptr;

			return iw6_asset;
		}

		zonetool::iw6::MapEnts* convert(MapEnts* asset, utils::memory::allocator& allocator)
		{
			// generate IW6 mapents
			return GenerateIW6MapEnts(asset, allocator);
		}

		void dump(MapEnts* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::map_ents::dump(converted_asset);
		}
	}
}
