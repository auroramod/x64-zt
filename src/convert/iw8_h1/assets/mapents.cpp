#include <std_include.hpp>

#include "map.hpp"

#include <h1/assets/mapents.hpp>
#include <h1/assets/netconststrings.hpp>

#include <utils/string.hpp>

#include <xsk/gsc/engine/h1.hpp>
#include <xsk/gsc/engine/iw8.hpp>

namespace zonetool::iw8::converter::h1::map
{
	namespace
	{
		namespace target = zonetool::h1;

		using entity = std::vector<std::pair<std::string, std::string>>;

		constexpr const char* net_const_string_tags[target::NETCONSTSTRINGTYPE_ASSET_COUNT]
		{
			"mdl", "mat", "rmb", "veh", "vfx", "loc", "snd", "sbx", "snl", "shk", "mnu", "tag",
			"hic", "nps", "mic", "sel", "wep", "att", "hnt", "anm", "fxt", "acl", "lui", "lsr",
		};

		constexpr const char* gametype_models[] // of common_mp, in every stock map
		{
			"com_bomb_objective", "com_bomb_objective_d", "com_cellphone_on", "com_plasticcase_beige_big",
			"h1_flag_mp_ctf_arab_blue", "h1_flag_mp_ctf_arab_red", "laptop_toughbook_01_open",
		};

		template <typename Context>
		const Context& get_context()
		{
			static const auto context = []
			{
				auto result = std::make_unique<Context>(xsk::gsc::instance::server);
				result->init(xsk::gsc::build::prod, {});
				return result;
			}();
			return *context;
		}

		std::string get_value(const entity& ent, const std::string_view key)
		{
			const auto pair = std::ranges::find(ent, key, &std::pair<std::string, std::string>::first);
			return pair == ent.end() ? "" : pair->second;
		}

		std::vector<entity> read_entities(const MapEnts* ents)
		{
			std::vector<entity> result;
			const std::string text(ents->entityString, strnlen(ents->entityString, ents->numEntityChars));
			for (const auto& line : utils::string::split(text, '\n'))
			{
				if (line.starts_with('{'))
				{
					result.emplace_back();
					continue;
				}

				const auto begin = line.find('"'), end = line.rfind('"');
				if (result.empty() || begin == std::string::npos || end <= begin)
				{
					continue;
				}

				auto name = line.substr(0, line.find(' '));
				if (!name.empty() && std::isdigit(static_cast<unsigned char>(name[0])))
				{
					name = get_context<xsk::gsc::iw8::context>().token_name(static_cast<std::uint32_t>(std::stoul(name)));
				}
				result.back().emplace_back(name, line.substr(begin + 1, end - begin - 1));
			}

			return result;
		}

		std::vector<entity> convert_entities(const source& map) // TODO: convert the triggers, the objects of the game modes and the models
		{
			std::vector<entity> result;
			std::map<std::string, unsigned int> dropped;
			for (const auto& ent : read_entities(map.map_ents))
			{
				const auto name = get_value(ent, "classname");
				if (name == "worldspawn")
				{
					result.push_back({{"classname", name}});
				}
				else if (name == "mp_global_intermission" || get_value(ent, "targetname") == "minimap_corner")
				{
					entity converted;
					for (const auto* key : {"classname", "targetname", "origin", "angles"})
					{
						if (const auto value = get_value(ent, key); !value.empty())
						{
							converted.emplace_back(key, value);
						}
					}
					result.push_back(std::move(converted));
				}
				else
				{
					dropped[name]++;
				}
			}

			std::string list;
			for (const auto& [name, count] : dropped)
			{
				list += std::format(" {}:{}", name, count);
			}
			ZONETOOL_WARNING("Entities that are not converted:%s", list.data());
			return result;
		}

		std::string write_entities(const std::vector<entity>& entities, const bool tokens)
		{
			std::string result;
			for (const auto& ent : entities)
			{
				result += "{\n";
				for (const auto& [key, value] : ent)
				{
					result += tokens ? std::format("{} \"{}\"\n", get_context<xsk::gsc::h1::context>().token_id(key), value) : std::format("\"{}\" \"{}\"\n", key, value);
				}
				result += "}\n";
			}

			return result;
		}

		std::vector<target::SpawnPointEntityRecord> convert_spawns(const MapEnts* ents)
		{
			std::vector<target::SpawnPointEntityRecord> result;
			std::map<std::string, unsigned int> names;
			for (auto i = 0u; i < ents->spawnList.spawnsCount; i++)
			{
				const auto& source = ents->spawnList.spawns[i];
				target::SpawnPointEntityRecord spawn{};
				spawn.index = static_cast<unsigned short>(result.size());
				spawn.name = static_cast<target::scr_string_t>(source.name);
				spawn.target = static_cast<target::scr_string_t>(source.target);
				spawn.script_noteworthy = static_cast<target::scr_string_t>(source.script_noteworthy);
				std::memcpy(spawn.origin, source.origin, sizeof(spawn.origin));
				std::memcpy(spawn.angles, source.angles, sizeof(spawn.angles));
				names[SL_ConvertToString(source.name)]++;
				result.push_back(spawn);
			}

			std::string list;
			for (const auto& [name, count] : names)
			{
				list += std::format(" {}:{}", name, count);
			}
			ZONETOOL_INFO("Spawns:%s", list.data());
			return result;
		}

		void dump_net_const_strings()
		{
			for (auto type = 0; type < target::NETCONSTSTRINGTYPE_ASSET_COUNT; type++)
			{
				const auto name = std::format("ncs_{}_level", net_const_string_tags[type]);
				target::NetConstStrings asset{};
				asset.name = name.data();
				asset.stringType = static_cast<target::NetConstStringType>(type);
				asset.sourceType = target::NETCONSTSTRINGSOURCE_MAP;
				if (type == target::NETCONSTSTRINGTYPE_XMODEL)
				{
					asset.entryCount = static_cast<unsigned int>(std::size(gametype_models));
					asset.stringList = const_cast<const char**>(gametype_models);
				}

				target::net_const_strings::dump(&asset);
				add_csv_row("netconststrings", name);
			}
		}
	}

	std::string get_entity_text(const source& map)
	{
		return write_entities(convert_entities(map), false);
	}

	void dump_entities(const source& map)
	{
		utils::memory::allocator allocator;
		const auto name = get_bsp_name();
		const auto text = write_entities(convert_entities(map), true);
		auto spawns = convert_spawns(map.map_ents);
		target::MapEnts asset{};
		asset.name = name.data();
		asset.entityString = allocator.duplicate_string(text);
		asset.numEntityChars = static_cast<int>(text.size());
		asset.spawnList.spawnsCount = static_cast<unsigned short>(spawns.size());
		asset.spawnList.spawns = spawns.data();
		target::map_ents::dump(&asset);
		add_csv_row("map_ents", name);
		dump_net_const_strings();
	}
}
