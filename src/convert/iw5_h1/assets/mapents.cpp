#include <std_include.hpp>
#include "../include.hpp"
#include "mapents.hpp"

#include <h1/assets/mapents.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace mapents
	{
		namespace
		{
			void make_spawn_list(const std::string& entity_string, zonetool::h1::SpawnPointRecordList& list, utils::memory::allocator& mem)
			{
				static const std::regex pair_expr(R"entity("([^"]*)"\s+"([^"]*)")entity");

				std::vector<zonetool::h1::SpawnPointEntityRecord> spawns;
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
					zonetool::h1::SpawnPointEntityRecord spawn{};
					spawn.target = SL_GetString("");
					spawn.script_noteworthy = SL_GetString("");
					spawn.targetname = SL_GetString("");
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
				list.spawns = mem.allocate_array<zonetool::h1::SpawnPointEntityRecord>(spawns.size());
				std::memcpy(list.spawns, spawns.data(), spawns.size() * sizeof(zonetool::h1::SpawnPointEntityRecord));
			}
		}

		zonetool::h1::MapEnts* GenerateH1MapEnts(MapEnts* asset, utils::memory::allocator& mem)
		{
			// allocate H1 MapEnts structure
			const auto h1_asset = mem.allocate<zonetool::h1::MapEnts>();

			h1_asset->name = asset->name.get();

			if (current_source_game() == source_game::iw5)
			{
				const auto str = convert_mapents_ids(
					std::string{ asset->entityString.get(), static_cast<size_t>(asset->numEntityChars) });
				h1_asset->entityString = const_cast<char*>(mem.duplicate_string(str));
				h1_asset->numEntityChars = static_cast<int>(str.size());
			}
			else
			{
				h1_asset->entityString = asset->entityString;
				h1_asset->numEntityChars = asset->numEntityChars;
			}

			h1_asset->trigger.count = asset->trigger.count;
			h1_asset->trigger.models = reinterpret_cast<zonetool::h1::TriggerModel*>(native(asset->trigger.models));
			h1_asset->trigger.hullCount = asset->trigger.hullCount;
			h1_asset->trigger.hulls = reinterpret_cast<zonetool::h1::TriggerHull*>(native(asset->trigger.hulls));
			h1_asset->trigger.slabCount = asset->trigger.slabCount;
			h1_asset->trigger.slabs = reinterpret_cast<zonetool::h1::TriggerSlab*>(native(asset->trigger.slabs));

			h1_asset->clientTrigger.trigger.count = asset->clientTrigger.trigger.count;
			h1_asset->clientTrigger.trigger.models = reinterpret_cast<zonetool::h1::TriggerModel*>(native(asset->clientTrigger.trigger.models));
			h1_asset->clientTrigger.trigger.hullCount = asset->clientTrigger.trigger.hullCount;
			h1_asset->clientTrigger.trigger.hulls = reinterpret_cast<zonetool::h1::TriggerHull*>(native(asset->clientTrigger.trigger.hulls));
			h1_asset->clientTrigger.trigger.slabCount = asset->clientTrigger.trigger.slabCount;
			h1_asset->clientTrigger.trigger.slabs = reinterpret_cast<zonetool::h1::TriggerSlab*>(native(asset->clientTrigger.trigger.slabs));
			h1_asset->clientTrigger.numClientTriggerNodes = asset->clientTrigger.numClientTriggerNodes;
			h1_asset->clientTrigger.clientTriggerAabbTree = reinterpret_cast<zonetool::h1::ClientTriggerAabbNode*>(native(asset->clientTrigger.clientTriggerAabbTree));
			h1_asset->clientTrigger.triggerStringLength = asset->clientTrigger.triggerStringLength;
			h1_asset->clientTrigger.triggerString = asset->clientTrigger.triggerString;

			auto allocate = [&](const short default_value = -1)
			{
				const auto count = asset->clientTrigger.trigger.count;
				auto memory = mem.allocate_array<short>(asset->clientTrigger.trigger.count);
				std::fill(memory, memory + count, default_value);
				return memory;
			};

			h1_asset->clientTrigger.triggerType = allocate(0);
			h1_asset->clientTrigger.visionSetTriggers = allocate();
			h1_asset->clientTrigger.lightSetTriggers = allocate();

			for (auto i = 0u; i < asset->clientTrigger.trigger.count; i++)
			{
				if ((asset->clientTrigger.triggerType[i] & CLIENT_TRIGGER_VISIONSET) != 0)
				{
					h1_asset->clientTrigger.triggerType[i] |= zonetool::h1::CLIENT_TRIGGER_VISIONSET;

					h1_asset->clientTrigger.visionSetTriggers[i] = asset->clientTrigger.triggerStringOffsets[i];
					h1_asset->clientTrigger.lightSetTriggers[i] = asset->clientTrigger.triggerStringOffsets[i];
				}
			}

			h1_asset->clientTrigger.clutTriggers = allocate(); // todo?
			h1_asset->clientTrigger.origins = reinterpret_cast<float(*)[3]>(native(asset->clientTrigger.origins));
			h1_asset->clientTrigger.scriptDelay = asset->clientTrigger.scriptDelay;
			h1_asset->clientTrigger.audioTriggers = asset->clientTrigger.audioTriggers;
			h1_asset->clientTrigger.blendLookup = allocate(); // todo?
			h1_asset->clientTrigger.unkTriggers = allocate(); // todo?
			h1_asset->clientTrigger.npcTriggers = allocate(); // todo?
			h1_asset->clientTrigger.contextTriggers = allocate(); // todo?
			h1_asset->clientTrigger.waterTriggers = allocate(); // todo?

			h1_asset->clientTriggerBlend.numClientTriggerBlendNodes = 0;
			h1_asset->clientTriggerBlend.blendNodes = nullptr;

			make_spawn_list(std::string{ h1_asset->entityString, static_cast<size_t>(h1_asset->numEntityChars) }, h1_asset->spawnList, mem);

			h1_asset->splineList.splineCount = 0;
			h1_asset->splineList.splines = nullptr;

			return h1_asset;
		}

		zonetool::h1::MapEnts* convert(MapEnts* asset, utils::memory::allocator& allocator)
		{
			// generate h1 mapents
			return GenerateH1MapEnts(asset, allocator);
		}

		void dump(MapEnts* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::h1::map_ents::dump(converted_asset);
		}
	}
}
