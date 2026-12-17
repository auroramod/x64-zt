#include <std_include.hpp>
#include "../include.hpp"
#include "mapents.hpp"

#include <iw6/assets/mapents.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace mapents
	{
		namespace
		{
			void make_spawn_list(const std::string& entity_string, zonetool::iw6::SpawnPointRecordList& list, utils::memory::allocator& mem)
			{
				static const std::regex pair_expr(R"entity("([^"]*)"\s+"([^"]*)")entity");

				std::vector<zonetool::iw6::SpawnPointEntityRecord> spawns;
				std::size_t cursor = 0;
				while (true)
				{
					const auto open = entity_string.find('{', cursor);
					const auto close = open == std::string::npos ? std::string::npos : entity_string.find('}', open + 1);
					if (close == std::string::npos)
					{
						break;
					}

					const auto entity = entity_string.substr(open, close - open + 1);
					cursor = close + 1;

					std::string classname;
					zonetool::iw6::SpawnPointEntityRecord spawn{};
					spawn.target = SL_GetString("");
					spawn.script_noteworthy = SL_GetString("");
					for (auto it = std::sregex_iterator(entity.begin(), entity.end(), pair_expr); it != std::sregex_iterator(); ++it)
					{
						const auto key = (*it)[1].str();
						const auto value = (*it)[2].str();
						if (key == "classname") classname = value;
						else if (key == "target") spawn.target = SL_GetString(value.data());
						else if (key == "script_noteworthy") spawn.script_noteworthy = SL_GetString(value.data());
						else if (key == "origin") std::sscanf(value.data(), "%f %f %f", &spawn.origin[0], &spawn.origin[1], &spawn.origin[2]);
						else if (key == "angles") std::sscanf(value.data(), "%f %f %f", &spawn.angles[0], &spawn.angles[1], &spawn.angles[2]);
					}

					if (classname.find("mp_") == std::string::npos || classname.find("_spawn") == std::string::npos)
					{
						continue;
					}

					spawn.index = static_cast<unsigned short>(spawns.size());
					spawn.name = SL_GetString(classname.data());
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

			if (current_source_game() == source_game::iw5)
			{
				const auto str = convert_mapents_ids(
					std::string{ asset->entityString.get(), static_cast<size_t>(asset->numEntityChars) });
				iw6_asset->entityString = const_cast<char*>(mem.duplicate_string(str));
				iw6_asset->numEntityChars = static_cast<int>(str.size());
			}
			else
			{
				iw6_asset->entityString = asset->entityString;
				iw6_asset->numEntityChars = asset->numEntityChars;
			}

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

			make_spawn_list(std::string{ iw6_asset->entityString, static_cast<size_t>(iw6_asset->numEntityChars) }, iw6_asset->spawnList, mem);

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
