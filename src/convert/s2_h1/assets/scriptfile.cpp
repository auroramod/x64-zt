#include <std_include.hpp>

#include "../include.hpp"
#include "fxeffectdef.hpp"
#include "sound.hpp"
#include "xanim.hpp"
#include "scriptfile.hpp"

#include <utils/compression.hpp>
#include <utils/string.hpp>

namespace zonetool::s2::converter::h1::scriptfile
{
	namespace
	{
		struct sound_emitter
		{
			std::string alias;
			std::string origin;
			std::string delay_min;
			std::string delay_max;
		};

		std::unordered_set<std::string> default_map_scripts;
		std::unordered_set<std::string> dumped_scripts;
		std::string createfx_source;
		std::string map_source;
		std::string fx_source;
		std::vector<sound_emitter> sound_emitters;
		std::vector<std::pair<std::string, std::string>> loop_effects; // effect key, arguments after it
		std::string room_tone_alias;

		std::string convert_name(std::string name)
		{
			if (utils::string::is_numeric(name))
			{
				const auto token = s2_context().token_name(std::atoi(name.data()));
				if (!token.starts_with("_id_"))
				{
					name = token;
				}
			}

			return name + ".gsc";
		}

		std::string decompile(const ScriptFile* asset)
		{
			auto& context = s2_context();
			const auto stack = utils::compression::zlib::decompress({asset->buffer, static_cast<std::size_t>(asset->compressedLen)});
			const auto assembly = context.disassembler().disassemble(
				std::vector<std::uint8_t>{asset->bytecode, asset->bytecode + asset->bytecodeLen},
				std::vector<std::uint8_t>{stack.begin(), stack.end()});

			const auto tree = context.decompiler().decompile(*assembly);
			const auto source = context.printer().print(*tree);
			return {source.begin(), source.end()};
		}

		std::string make_art_script(const std::string& map)
		{
			return std::format("main()\n{{\n    level.tweakfile = 1;\n    maps\\createart\\{0}_fog_hdr::setupfog();\n    visionsetnaked( \"{0}\", 0 );\n}}\n", map);
		}

		std::unordered_map<std::string, std::vector<std::string>> split_functions(const std::string& source)
		{
			static const std::regex header(R"re((\w+)\(.*\))re");
			std::unordered_map<std::string, std::vector<std::string>> result;
			std::vector<std::string>* current = nullptr;
			for (auto line : utils::string::split(source, '\n'))
			{
				if (line.ends_with('\r'))
				{
					line.pop_back();
				}

				std::smatch match;
				if (!current && std::regex_match(line, match, header))
				{
					current = &result[match[1].str()];
				}

				if (current)
				{
					current->emplace_back(line);
					if (line == "}")
					{
						current = nullptr;
					}
				}
			}

			return result;
		}

		std::vector<std::string> split_statements(const std::string& source)
		{
			std::string code;
			for (const auto& line : utils::string::split(source, '\n'))
			{
				code += line.substr(0, line.find("//")) + " ";
			}

			return utils::string::split(code, ';');
		}

		void read_loop_effects(const std::string& source)
		{
			static const std::regex loop_call(R"re((?:playloopedfx|_func_14a)\s*\(\s*level\._effect\[\s*"([^"]+)"\s*\]\s*,(.*)\)\s*$)re", std::regex::icase);
			static const std::regex call_name(R"re((\w+)\s*\()re");

			for (const auto& statement : split_statements(source))
			{
				std::smatch match;
				if (!std::regex_search(statement, match, loop_call))
				{
					continue;
				}

				const auto arguments = match[2].str();
				const auto supported = std::all_of(std::sregex_iterator(arguments.begin(), arguments.end(), call_name), std::sregex_iterator(), [](const std::smatch& call)
				{
					const auto name = utils::string::to_lower(call[1].str());
					return name == "anglestoforward" || name == "anglestoup";
				});

				if (!supported)
				{
					ZONETOOL_WARNING("fx script: dropping looped effect \"%s\" with s2 calls", match[1].str().data());
					continue;
				}

				loop_effects.emplace_back(match[1].str(), arguments);
			}
		}

		void read_room_tone(const std::string& source)
		{
			static const std::regex csnd_play_2d(R"re(_func_351\s*\(\s*"([^"]+)"\s*,\s*undefined\s*,\s*undefined\s*,)re", std::regex::icase); // csnd_play(alias, ent, origin, ...)

			std::smatch match;
			if (!room_tone_alias.empty() || !source.contains("\"ambient_package\"") || !std::regex_search(source, match, csnd_play_2d))
			{
				return;
			}

			if (const auto* alias = sound::find_alias(match[1].str()); alias && alias->flags & 1)
			{
				room_tone_alias = match[1].str();
			}
		}

		std::string make_room_tone(const std::string& alias)
		{
			return std::format(R"gsc(
room_tone()
{{
	triggers = getentarray( "ambient_package", "targetname" );
	for ( ;; )
	{{
		foreach ( player in getentarray( "player", "classname" ) )
		{{
			inside = false;
			if ( isalive( player ) )
			{{
				foreach ( trigger in triggers )
				{{
					if ( player istouching( trigger ) )
					{{
						inside = true;
						break;
					}}
				}}
			}}

			if ( inside && !isdefined( player.room_tone ) )
			{{
				player.room_tone = "{0}";
				player playlocalsound( "{0}" );
			}}
			else if ( !inside && isdefined( player.room_tone ) )
			{{
				player stoplocalsound( player.room_tone );
				player.room_tone = undefined;
			}}
		}}

		wait 0.25;
	}}
}}
)gsc", alias);
		}

		std::string make_map_script(const std::string& map, const std::string& source) // TODO: convert the precache and lighting scripts, reverb and the ambient alias
		{
			static const std::regex game_line(R"re(\s*game\["(attackers|defenders)"\] = .*;\s*)re");
			static const std::regex minimap_line(R"re(\s*maps\\mp\\_compass::setupminimap\(\s*"([^"]+)"\s*\);\s*)re", std::regex::icase);
			static const std::regex thread_line(R"re(\s*thread (\w+)\(\s*\);\s*)re");
			static const std::regex anim_call(R"re(scriptmodelplayanim\w*\( "([^"]+)")re");
			static const std::regex model_call(R"re(setmodel\( "([^"]+)")re");

			const auto functions = split_functions(source);
			const auto main = functions.find("main");
			std::string body, extra, precache;
			std::set<std::string> anims, models;
			for (const auto& line : main != functions.end() ? main->second : std::vector<std::string>{})
			{
				std::smatch match;
				if (std::regex_match(line, game_line))
				{
					body += line + "\n";
				}
				else if (std::regex_match(line, match, minimap_line))
				{
					if (db_find_x_asset_header_safe(ASSET_TYPE_MATERIAL, match[1].str()).material)
					{
						body += std::format("    maps\\mp\\_compass::setupminimap( \"{}\" );\n", match[1].str());
					}
					else
					{
						ZONETOOL_WARNING("map script: compass material \"%s\" is not loaded", match[1].str().data());
					}
				}
				else if (std::regex_match(line, match, thread_line) && functions.contains(match[1].str()) && match[1].str() != "main")
				{
					body += line + "\n";
					extra += "\n";
					for (const auto& function_line : functions.at(match[1].str()))
					{
						if (function_line.contains("_id_"))
						{
							ZONETOOL_WARNING("map script: dropping s2 call \"%s\"", function_line.data());
							continue;
						}

						for (auto it = std::sregex_iterator(function_line.begin(), function_line.end(), anim_call); it != std::sregex_iterator(); ++it)
						{
							anims.insert((*it)[1].str());
						}

						for (auto it = std::sregex_iterator(function_line.begin(), function_line.end(), model_call); it != std::sregex_iterator(); ++it)
						{
							models.insert((*it)[1].str());
						}

						extra += function_line + "\n";
					}
				}
			}

			for (const auto& anim : anims)
			{
				if (!xanim::dump_used(anim))
				{
					ZONETOOL_WARNING("map script: xanim \"%s\" is not converted", anim.data());
				}

				precache += std::format("    precachempanim( \"{}\" );\n", anim);
			}

			for (const auto& model : models)
			{
				precache += std::format("    precachemodel( \"{}\" );\n", model);
			}

			auto script = std::format("main()\n{{\n{}    maps\\createart\\{}_art::main();\n", precache, map);
			if (source.contains(std::format("maps\\mp\\{}_fx::main()", map)))
			{
				script += std::format("    maps\\mp\\{}_fx::main();\n", map);
			}

			script += "    maps\\mp\\_load::main();\n";
			if (!room_tone_alias.empty() && sound::dump_used(room_tone_alias))
			{
				body += "    thread room_tone();\n";
				extra += make_room_tone(room_tone_alias);
			}

			return script + body + "}\n" + extra;
		}

		std::string make_fx_script(const std::string& map, const std::string& source)
		{
			static const std::regex loadfx_line(R"re(\s*level\._effect\[\s*"([^"]+)"\s*\] = loadfx\(\s*"([^"]+)"\s*\);\s*)re");

			std::string script = "main()\n{\n";
			std::unordered_set<std::string> keys;
			for (const auto& line : utils::string::split(source, '\n'))
			{
				std::smatch match;
				if (!std::regex_match(line, match, loadfx_line))
				{
					continue;
				}

				const auto effect = db_find_x_asset_header_safe(ASSET_TYPE_FX, match[2].str()).fx;
				if (!effect)
				{
					ZONETOOL_WARNING("fx script: effect \"%s\" is not loaded, dropping it", match[2].str().data());
					continue;
				}

				fxeffectdef::dump(effect);
				keys.insert(match[1].str());
				script += std::format("\tlevel._effect[ \"{}\" ] = loadfx( \"{}\" );\n", match[1].str(), match[2].str());
			}

			std::string loops;
			for (const auto& [key, arguments] : loop_effects)
			{
				if (keys.contains(key))
				{
					loops += std::format("\tplayloopedfx( level._effect[ \"{}\" ],{} );\n", key, arguments);
				}
			}

			if (!loops.empty())
			{
				script += "\tthread loop_effects();\n";
			}

			script += std::format("\n/#\n    if ( getdvar( \"clientSideEffects\" ) != \"1\" )\n        maps\\createfx\\{}_fx::main();\n#/\n\n}}\n", map);
			return loops.empty() ? script : script + "\nloop_effects()\n{\n\twait 0.05;\n" + loops + "}\n";
		}

		std::optional<std::array<float, 3>> parse_vector(const std::string& text)
		{
			const auto parts = utils::string::split(text, ',');
			if (parts.size() != 3)
			{
				return {};
			}

			std::array<float, 3> result{};
			for (auto i = 0u; i < result.size(); i++)
			{
				char* end{};
				result[i] = std::strtof(parts[i].data(), &end);
				if (end == parts[i].data())
				{
					return {};
				}
			}

			return result;
		}

		std::string format_vector(const std::array<float, 3>& vector)
		{
			return std::format("{}, {}, {}", vector[0], vector[1], vector[2]);
		}

		void add_line_emitters(const std::string& alias, const std::array<float, 3>& start, const std::array<float, 3>& end, const float spacing, std::vector<sound_emitter>& emitters)
		{
			const std::array<float, 3> segment{end[0] - start[0], end[1] - start[1], end[2] - start[2]};
			const auto length = std::sqrt(segment[0] * segment[0] + segment[1] * segment[1] + segment[2] * segment[2]);
			const auto count = std::max(1, static_cast<int>(std::ceil(length / spacing)));
			for (auto i = 0; i < count; i++)
			{
				const auto t = (i + 0.5f) / count;
				emitters.push_back({alias, format_vector({start[0] + segment[0] * t, start[1] + segment[1] * t, start[2] + segment[2] * t})});
			}
		}

		void read_sound_emitters(const std::string& source, std::vector<sound_emitter>& emitters)
		{
			static const std::regex emitter_line(R"re(\s*\w+::_id_6842\( "([^"]+)", undefined, \( (.*) \) \);\s*)re");
			static const std::regex emitter_call(R"re(\w+\(\s*"([^"]+)"\s*,\s*\(([^()]+)\)\s*(?:,\s*\(([^()]+)\))?\s*(?:,\s*([-\d.]+)\s*,\s*([-\d.]+))?\s*\);)re"); // alias, origin[, end][, delay_min, delay_max]

			for (const auto& line : utils::string::split(source, '\n'))
			{
				std::smatch match;
				if (std::regex_match(line, match, emitter_line))
				{
					emitters.push_back({match[1].str(), match[2].str()});
					continue;
				}

				if (!std::regex_search(line, match, emitter_call))
				{
					continue;
				}

				const auto alias = match[1].str();
				const auto* s2_alias = sound::find_alias(alias);
				const auto start = parse_vector(match[2].str());
				const auto end = match[3].matched ? parse_vector(match[3].str()) : std::nullopt;
				if (!s2_alias || !start)
				{
					continue;
				}

				const auto looping = (s2_alias->flags & 1) != 0;
				if (match[4].matched)
				{
					emitters.push_back({alias, format_vector(*start), match[4].str(), match[5].str()});
				}
				else if (looping && end)
				{
					add_line_emitters(alias, *start, *end, std::max(128.0f, s2_alias->distMax * 0.5f), emitters); // s2 line emitters follow the listener along the line
				}
				else if (looping && !match[3].matched)
				{
					emitters.push_back({alias, format_vector(*start)});
				}
			}
		}

		std::string make_sound_emitters(const std::vector<sound_emitter>& emitters, int& count)
		{
			std::string body;
			auto intervals = 0;
			for (const auto& emitter : emitters)
			{
				if (!emitter.delay_min.empty() && intervals == 240) // client createfx interval sound array size
				{
					ZONETOOL_WARNING("createfx: dropping interval sound \"%s\", H1 keeps 240", emitter.alias.data());
					continue;
				}

				if (!sound::dump_used(emitter.alias))
				{
					continue;
				}

				count++;
				body += std::format("\n\tent = {}();\n\tent set_origin_and_angles( ({}), (270, 0, 0) );\n",
					emitter.delay_min.empty() ? "createLoopSound" : "createIntervalSound", emitter.origin);
				if (!emitter.delay_min.empty())
				{
					intervals++;
					body += std::format("\tent.v[ \"delay_min\" ] = {};\n\tent.v[ \"delay_max\" ] = {};\n", emitter.delay_min, emitter.delay_max); // the client parser needs the delays before the alias
				}

				body += std::format("\tent.v[ \"soundalias\" ] = \"{}\";\n", emitter.alias);
			}

			return body;
		}

		std::string make_createfx_script(const std::string& source, const std::vector<sound_emitter>& emitters)
		{
			static const std::regex create_line(R"re(\s*(?:var_\d+|ent) = (?:common_scripts\\utility::)?(create\w+)\(\s*(.*?)\s*\);\s*)re");
			static const std::regex origin_line(R"re(\s*(?:var_\d+|ent) (?:common_scripts\\_createfx::)?set_origin_and_angles\( (.*) \);\s*)re");
			static const std::regex key_line(R"re(\s*(?:var_\d+|ent)\.v\[\s*"([^"]+)"\s*\] = (.*);\s*)re");
			static const std::unordered_map<std::string, std::string> create_names
			{
				{"createoneshoteffect", "createOneshotEffect"},
				{"createloopeffect", "createLoopEffect"},
				{"createloopsound", "createLoopSound"},
				{"createexploder", "createExploder"},
				{"createintervalsound", "createIntervalSound"},
				{"createreactiveent", "createReactiveEnt"},
			};

			static const std::unordered_map<std::string, std::vector<std::string>> key_orders // order the client parser reads the keys in
			{
				{"createOneshotEffect", {"fxid", "delay", "platform", "soundalias"}},
				{"createLoopSound", {"platform", "soundalias"}},
				{"createIntervalSound", {"platform", "delay_min", "delay_max", "soundalias"}},
				{"createReactiveEnt", {"platform", "soundalias", "reactive_radius"}},
			};

			std::string body, create;
			std::vector<std::pair<std::string, std::string>> keys;
			auto count = 0;
			const auto flush_keys = [&]
			{
				if (const auto order = key_orders.find(create); order != key_orders.end())
				{
					std::ranges::stable_sort(keys, {}, [&](const std::pair<std::string, std::string>& key)
					{
						return std::ranges::find(order->second, key.first) - order->second.begin();
					});
				}

				for (const auto& [key, value] : keys)
				{
					body += std::format("\tent.v[ \"{}\" ] = {};\n", key, value);
				}

				keys.clear();
			};

			for (const auto& line : utils::string::split(source, '\n'))
			{
				std::smatch match;
				if (std::regex_match(line, match, create_line))
				{
					flush_keys();
					const auto name = create_names.find(utils::string::to_lower(match[1].str()));
					create = name != create_names.end() ? name->second : match[1].str();
					body += match[2].length() ? std::format("\n\tent = {}( {} );\n", create, match[2].str()) : std::format("\n\tent = {}();\n", create);
					count++;
				}
				else if (std::regex_match(line, match, origin_line))
				{
					body += std::format("\tent set_origin_and_angles( {} );\n", match[1].str());
				}
				else if (std::regex_match(line, match, key_line))
				{
					keys.emplace_back(match[1].str(), match[2].str());
				}
			}

			flush_keys();

			body += make_sound_emitters(emitters, count);
			return std::format("//_createfx generated. Do not touch!!\n#include common_scripts\\utility;\n#include common_scripts\\_createfx;\n\n\nmain()\n{{\n\t// CreateFX fx entities placed: {}{}}}\n", count, body);
		}

		std::string make_default_map_script()
		{
			return "main()\n{\n    maps\\mp\\_load::main();\n    game[\"attackers\"] = \"allies\";\n    game[\"defenders\"] = \"axis\";\n}\n";
		}

		bool is_map_script(const std::string& name)
		{
			const auto map = filesystem::get_fastfile();
			return name == std::format("maps/mp/{}.gsc", map) || name == std::format("maps/mp/{}_fx.gsc", map)
				|| name == std::format("maps/createfx/{}_fx.gsc", map) || name == std::format("maps/mp/{}_aud.gsc", map)
				|| name == std::format("maps/createart/{}_art.gsc", map);
		}

		bool is_map_extra_script(const std::string& name)
		{
			return name.starts_with(std::format("maps/mp/{}_", filesystem::get_fastfile())) && name.ends_with(".gsc");
		}

		void dump_script(const std::string& name, const std::string& source)
		{
			write_file(name, source);
			add_csv_row("rawfile", name);
			dumped_scripts.insert(name);
		}
	}

	xsk::gsc::s2::context& s2_context()
	{
		static auto context = []
		{
			auto result = std::make_unique<xsk::gsc::s2::context>(xsk::gsc::instance::server);
			result->init(xsk::gsc::build::prod, {});
			return result;
		}();
		return *context;
	}

	void dump(ScriptFile* asset)
	{
		if (!asset->buffer || !asset->bytecode)
		{
			return;
		}

		const auto name = convert_name(asset->name);
		if (!is_map_script(name) && !is_map_extra_script(name))
		{
			return;
		}

		try
		{
			dump_source(name, name.starts_with("maps/createart/") ? std::string{} : decompile(asset));
		}
		catch (const std::exception& e)
		{
			ZONETOOL_WARNING("scriptfile \"%s\" does not decompile: %s", asset->name, e.what());
		}
	}

	bool dump_source(const std::string& name, const std::string& source)
	{
		const auto map = filesystem::get_fastfile();
		if (!is_map_script(name))
		{
			if (!is_map_extra_script(name))
			{
				return false;
			}

			read_sound_emitters(source, sound_emitters);
			read_loop_effects(source);
			read_room_tone(source);
			return true;
		}

		read_loop_effects(source);
		if (name == std::format("maps/createart/{}_art.gsc", map))
		{
			dump_script(name, make_art_script(map));
		}
		else if (name == std::format("maps/mp/{}.gsc", map))
		{
			map_source = source;
		}
		else if (name == std::format("maps/mp/{}_fx.gsc", map))
		{
			fx_source = source;
		}
		else if (name == std::format("maps/createfx/{}_fx.gsc", map))
		{
			createfx_source = source;
		}
		else
		{
			read_sound_emitters(source, sound_emitters);
		}

		return true;
	}

	void add_default_map_script(const std::string& name)
	{
		default_map_scripts.insert(name);
	}

	void finish()
	{
		const auto map = filesystem::get_fastfile();
		if (!map_source.empty())
		{
			dump_script(std::format("maps/mp/{}.gsc", map), make_map_script(map, map_source));
		}

		if (!fx_source.empty())
		{
			dump_script(std::format("maps/mp/{}_fx.gsc", map), make_fx_script(map, fx_source));
		}

		if (!createfx_source.empty() || !sound_emitters.empty())
		{
			dump_script(std::format("maps/createfx/{}_fx.gsc", map), make_createfx_script(createfx_source, sound_emitters));
		}

		createfx_source.clear();
		map_source.clear();
		fx_source.clear();
		sound_emitters.clear();
		loop_effects.clear();
		room_tone_alias.clear();

		for (const auto& name : default_map_scripts)
		{
			if (!dumped_scripts.contains(name))
			{
				dump_script(name, make_default_map_script());
			}
		}

		default_map_scripts.clear();
		dumped_scripts.clear();
	}
}
