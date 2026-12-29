#include <std_include.hpp>
#include "../include.hpp"
#include "sound.hpp"

#include <utils/string.hpp>

#include <h1/assets/loadedsound.hpp>

#include <regex>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace sound
		{
			namespace
			{
				namespace target = zonetool::iw7;
				namespace builder = target::sound_builder;

				alias_converter_t alias_converter = nullptr;
				std::unique_ptr<utils::memory::allocator> converted_memory;
				std::unordered_map<std::string, const target::SndAliasList*> converted_lists;

				struct audio_file
				{
					std::string name;
					std::string data;
					bool streamed = false;
				};

				std::string clean_name(std::string path)
				{
					path = utils::string::to_lower(std::move(path));
					std::ranges::replace(path, '\\', '/');
					if (path.starts_with("sound/"))
					{
						path.erase(0, 6);
					}

					const auto dot = path.find_last_of('.');
					if (dot != std::string::npos)
					{
						path.erase(dot);
					}

					return path;
				}

				void read_stream(const StreamFileName& file, audio_file& audio)
				{
					if (const auto data = file.fileIndex ? loaded_sound::read_stream_file(file) : std::nullopt)
					{
						audio.data = *data;
					}
				}

				void read_loaded(const LoadedSound* sound, audio_file& audio)
				{
					if (!sound)
					{
						return;
					}

					if (sound->name && *sound->name)
					{
						audio.name = clean_name(sound->name);
					}

					if (sound->filename.fileIndex)
					{
						read_stream(sound->filename, audio);
					}
					else if (sound->info.data && sound->info.loadedSize > 4)
					{
						audio.data.assign(sound->info.data, sound->info.loadedSize);
					}
				}

				std::optional<audio_file> read_audio(const snd_alias_t& alias)
				{
					if (!alias.soundFile)
					{
						return {};
					}

					audio_file audio{};
					const auto& file = *alias.soundFile;
					switch (file.type)
					{
					case SAT_LOADED:
						read_loaded(file.u.loadSnd, audio);
						break;
					case SAT_STREAMED:
					{
						const auto& stream = file.u.streamSnd.filename;
						audio.streamed = true;
						if (stream.fileIndex)
						{
							read_stream(stream, audio);
							audio.name = std::format("h1_s{}_{}", stream.fileIndex, stream.info.packed.offset);
						}
						break;
					}
					case SAT_PRIMED:
					{
						const auto& stream = file.u.primedSnd.streamedPart;
						read_loaded(file.u.primedSnd.loadedPart, audio);
						audio.streamed = true;
						if (stream.fileIndex)
						{
							read_stream(stream, audio);
							audio.name = audio.name.empty() ? std::format("h1_p{}_{}", stream.fileIndex, stream.info.packed.offset) : audio.name;
						}
						break;
					}
					default:
						break;
					}

					if (audio.name.empty() || !audio.data.starts_with("fLaC"))
					{
						ZONETOOL_WARNING("Sound \"%s\" has no FLAC data (type %d)", alias.aliasName, file.type);
						return {};
					}

					return audio;
				}

				target::SndAlias convert_alias(const snd_alias_t& alias, const audio_file& audio, utils::memory::allocator& allocator)
				{
					SoundAliasFlags flags{};
					flags.intValue = alias.flags;
					const auto is_3d = !flags.packed.spatializedIs3D; // set on 2d beds only

					auto new_alias = builder::make_alias(alias.aliasName);
					new_alias.subtitle = alias.subtitle;
					new_alias.secondaryAliasName = alias.secondaryAliasName;
					new_alias.assetFileName = allocator.duplicate_string(audio.name);
					new_alias.volMin = std::clamp(alias.volMin, 0.0f, 1.0f);
					new_alias.volMax = std::clamp(alias.volMax, 0.0f, 1.0f);
					new_alias.volModIndex = *builder::find_index(is_3d ? "emitter" : "ambience", target::VOLMODS);
					new_alias.pitchMin = alias.pitchMin > 0.0f ? alias.pitchMin : 1.0f;
					new_alias.pitchMax = alias.pitchMax > 0.0f ? alias.pitchMax : 1.0f;
					new_alias.distMin = alias.distMin > 0.0f ? alias.distMin : 40.0f;
					new_alias.distMax = alias.distMax > new_alias.distMin ? alias.distMax : 800.0f;
					new_alias.donutFadeEnd = new_alias.distMin;
					new_alias.probability = alias.probability > 0.0f ? alias.probability : 1.0f;
					new_alias.masterPriority = 50;
					new_alias.slavePercentage = 1.0f;
					new_alias.reverbMultiplier = is_3d ? 0.031622f : 0.0f;
					if (is_3d)
					{
						new_alias.volumeFalloffCurveIndex = static_cast<unsigned char>(*builder::find_index("exponential_40db", target::vf_curves_s));
					}

					const auto is_large = !(flags.packed.looping && is_3d) && audio.data.size() > 512u * 1024u;
					new_alias.flags.type = audio.streamed || is_large ? target::SAT_STREAMED : target::SAT_LOADED;
					new_alias.flags.channel = *builder::find_index(is_3d ? "amb_elm_unres_3d" : "amb_bed_2d", target::ENTCHANNELS);
					new_alias.flags.looping = flags.packed.looping ? (flags.packed.randomLooping ? 3 : 1) : 0;
					return new_alias;
				}

				const StringTable* find_table(const std::string& name)
				{
					return db_find_x_asset_header_safe(ASSET_TYPE_STRINGTABLE, std::format("soundtables/{}.csv", name)).stringTable;
				}

				void read_table(const StringTable* table, builder::table_settings& settings)
				{
					if (!table)
					{
						return;
					}

					std::vector<std::string> columns;
					for (auto row = 0; row < table->rowCount; row++)
					{
						const auto get_cell = [&](const int column) -> std::string
						{
							const auto* text = table->values[row * table->columnCount + column].string;
							return text ? text : "";
						};

						const auto get = [&](const std::string_view name) -> std::string
						{
							const auto column = std::ranges::find(columns, name);
							return column == columns.end() ? std::string{} : get_cell(static_cast<int>(column - columns.begin()));
						};

						const auto name = get_cell(0);
						if (name.ends_with("_name") || name.ends_with("_names"))
						{
							columns.clear();
							for (auto column = 0; column < table->columnCount; column++)
							{
								columns.push_back(get_cell(column));
							}
							continue;
						}

						if (columns.empty() || name.empty())
						{
							continue;
						}

						if (columns[0].starts_with("zone_name"))
						{
							const auto ambience = get("streamed_ambience");
							settings.zones.push_back(
							{
								.name = name,
								.ambience = ambience.empty() ? get("ambience") : ambience,
								.ambient_def = get("ambient_name"),
								.mix = get("mix"),
								.reverb = get("reverb"),
								.filter = get("filter"),
								.occlusion = get("occlusion"),
								.player_adsr = get("player_adsr"),
							});
						}
						else if (columns[0].starts_with("reverb_name"))
						{
							settings.reverbs.push_back(
							{
								.name = name,
								.room_type = get("roomtype"),
								.dry_level = std::strtof(get("drylevel").data(), nullptr),
								.wet_level = std::strtof(get("wetlevel").data(), nullptr),
								.fade_time = std::strtof(get("fade").data(), nullptr),
							});
						}
					}
				}

				builder::table_settings read_tables(const std::string& map)
				{
					builder::table_settings settings{};
					read_table(find_table(map), settings);

					builder::table_settings shared{};
					read_table(find_table("common_mp"), shared);
					read_table(find_table("mp_defaults"), shared);
					settings.reverbs.insert(settings.reverbs.end(), shared.reverbs.begin(), shared.reverbs.end());
					return settings;
				}
			}

			void set_alias_converter(const alias_converter_t converter)
			{
				alias_converter = converter;
			}

			std::vector<emitter> find_emitters(const std::string& createfx_source)
			{
				const auto text = target::level_builder::strip_script_comments(createfx_source);
				const std::regex statement(R"re(ent\s*=\s*(?:[\w\\]+::)?create(\w+)\s*\([^)]*\)\s*;)re"
					R"re(|ent\s+set_origin_and_angles\s*\(\s*(\([^)]*\))\s*,\s*(\([^)]*\))\s*\)\s*;)re"
					R"re(|ent\.v\s*\[\s*"([^"]+)"\s*\]\s*=\s*([^;]+);)re", std::regex_constants::icase);

				std::vector<emitter> entities;
				std::smatch match;
				for (auto begin = text.cbegin(); std::regex_search(begin, text.cend(), match, statement); begin = match[0].second)
				{
					if (match[1].matched)
					{
						const auto kind = utils::string::to_lower(match[1].str());
						entities.push_back({.kind = kind == "oneshoteffect" ? "loopsound" : kind});
						continue;
					}

					if (entities.empty())
					{
						continue;
					}

					auto& entity = entities.back();
					if (match[2].matched)
					{
						entity.origin = match[2].str();
						entity.angles = match[3].str();
						continue;
					}

					const auto key = utils::string::to_lower(match[4].str());
					auto value = match[5].str();
					if (key == "origin")
					{
						entity.origin = value;
					}
					else if (key == "angles")
					{
						entity.angles = value;
					}
					else if (key == "soundalias")
					{
						std::erase(value, '"');
						entity.alias = value;
					}
					else if (key == "delay_min")
					{
						entity.delay_min = value;
					}
					else if (key == "delay_max")
					{
						entity.delay_max = value;
					}
				}

				std::erase_if(entities, [](const emitter& entity)
				{
					return entity.origin.empty() || entity.alias.empty() || (entity.kind != "loopsound" && entity.kind != "intervalsound");
				});
				return entities;
			}

			std::string port_emitters(const std::vector<emitter>& emitters, const std::unordered_set<std::string>& aliases)
			{
				std::string body;
				for (const auto& entity : emitters)
				{
					if (!aliases.contains(utils::string::to_lower(entity.alias)))
					{
						continue;
					}

					body += std::format("\n    ent = scripts\\common\\createfx::create{}();", entity.kind);
					body += std::format("\n    ent scripts\\common\\createfx::set_origin_and_angles( {}, {} );", entity.origin, entity.angles);
					body += std::format("\n    ent.v[\"soundalias\"] = \"{}\";", entity.alias);
					if (entity.kind == "intervalsound")
					{
						body += std::format("\n    ent.v[\"delay_min\"] = {};\n    ent.v[\"delay_max\"] = {};", entity.delay_min, entity.delay_max);
					}
				}

				return body;
			}

			target::SndAliasList* convert(const std::string& name, utils::memory::allocator& allocator)
			{
				const auto* list = db_find_x_asset_header_safe(ASSET_TYPE_SOUND, name).sound;
				if (!list || !list->head)
				{
					return nullptr;
				}

				std::vector<target::SndAlias> aliases;
				for (auto i = 0; i < list->count; i++)
				{
					if (const auto audio = read_audio(list->head[i]))
					{
						builder::dump_flac(audio->name, audio->data);
						aliases.push_back(convert_alias(list->head[i], *audio, allocator));
					}
				}

				auto* new_list = allocator.allocate<target::SndAliasList>();
				new_list->aliasName = list->aliasName;
				new_list->count = static_cast<int>(aliases.size());
				new_list->head = allocator.allocate_array<target::SndAlias>(aliases.size());
				std::ranges::copy(aliases, new_list->head);
				return new_list;
			}

			const target::SndAliasList* find(const std::string& name)
			{
				const auto [list, inserted] = converted_lists.try_emplace(utils::string::to_lower(name), nullptr);
				if (inserted)
				{
					if (!converted_memory)
					{
						converted_memory = std::make_unique<utils::memory::allocator>();
					}

					list->second = alias_converter ? alias_converter(list->first, *converted_memory) : convert(list->first, *converted_memory);
				}
				return list->second;
			}

			std::unordered_set<std::string> dump_bank(const std::string& map, const std::set<std::string>& aliases,
				const target::level_builder::stock_map& stock_map)
			{
				const auto settings = read_tables(map);
				std::vector<std::string> names(aliases.begin(), aliases.end());
				for (const auto& zone : settings.zones)
				{
					names.push_back(zone.ambience);
				}

				std::vector<target::SndAliasList> lists;
				std::unordered_set<std::string> seen;
				std::unordered_set<std::string> converted;
				for (auto i = 0u; i < names.size(); i++)
				{
					const auto name = utils::string::to_lower(names[i]);
					if (name.empty() || !seen.insert(name).second)
					{
						continue;
					}

					const auto* list = find(name);
					if (!list || !list->count)
					{
						ZONETOOL_WARNING("Sound alias \"%s\" is not converted", names[i].data());
						continue;
					}

					for (auto j = 0; j < list->count; j++)
					{
						if (list->head[j].secondaryAliasName)
						{
							names.emplace_back(list->head[j].secondaryAliasName);
						}
					}

					lists.push_back(*list);
					converted.insert(name);
				}

				if (!lists.empty())
				{
					target::sound_builder::dump_bank(map, lists, settings, stock_map);
					ZONETOOL_INFO("Converted %zu sound aliases and %zu sound zones of map \"%s\"", lists.size(), settings.zones.size(), map.data());
				}

				return converted;
			}

			void clear()
			{
				converted_lists.clear();
				converted_memory.reset();
			}
		}
	}
}
