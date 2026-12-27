#include <std_include.hpp>
#include "../include.hpp"
#include "scriptfile.hpp"

#include <xsk/gsc/engine/iw6_pc.hpp>

#include <utils/string.hpp>
#include <utils/compression.hpp>

namespace zonetool::iw6
{
	namespace converter::h1
	{
		xsk::gsc::iw6_pc::context& gsc_context()
		{
			static xsk::gsc::iw6_pc::context context{xsk::gsc::instance::server};
			return context;
		}

		namespace scriptfile
		{
			std::string convert_name(std::string gsc_name)
			{
				if (utils::string::is_numeric(gsc_name))
				{
					const auto name = gsc_context().token_name(std::atoi(gsc_name.data()));
					if (!name.starts_with("_id_"))
					{
						gsc_name = name;
					}
				}
				gsc_name.append(".gsc");

				return gsc_name;
			}

			std::string decompile_script(ScriptFile* asset)
			{
				auto& decompiler = gsc_context().decompiler();
				auto& disassembler = gsc_context().disassembler();

				const std::string stack_compressed{ asset->buffer, static_cast<std::uint32_t>(asset->compressedLen) };
				const auto decompressed_stack = utils::compression::zlib::decompress(stack_compressed);

				const std::vector<std::uint8_t> stack{ decompressed_stack.begin(), decompressed_stack.end() };
				const std::vector<std::uint8_t> bytecode{ asset->bytecode, asset->bytecode + asset->bytecodeLen };

				const auto disasm = disassembler.disassemble(bytecode, stack);
				const auto decomp = decompiler.decompile(*disasm);

				const auto decomp_data = gsc_context().printer().print(*decomp);
				return {decomp_data.begin(), decomp_data.end()};
			}

			void fixup_script(std::string& data)
			{
				data = std::regex_replace(data, std::regex("common_scripts\\\\utility::waitframe"), "waitframe");
				data = std::regex_replace(data, std::regex("common_scripts\\\\utility::exploder"), "common_scripts\\_exploder::exploder");
				data = std::regex_replace(data, std::regex("= \"destructible_toy\";"), "= \"destructible_car\";"); // h1 toys must be scriptables
			}

			ScriptFile* find_script(const std::string& name)
			{
				ScriptFile* script = nullptr;
				db_enum_assets(ASSET_TYPE_SCRIPTFILE, [&](void* header)
				{
					auto* asset = static_cast<ScriptFile*>(header);
					if (convert_name(asset->name) == name)
					{
						script = asset;
					}
				});
				return script;
			}

			std::string get_map_script_name()
			{
				return std::format("maps/mp/{}", filesystem::get_fastfile());
			}

			void start_common_script(std::string& map_script, const std::string& name)
			{
				static const std::regex load_expression(R"((\r?\n[ \t]*)maps\\mp\\_load::main\(\);)");
				map_script = std::regex_replace(map_script, load_expression,
					"$&$1if ( !level.createfx_enabled )$1    thread common_scripts\\" + name + "::init();", std::regex_constants::format_first_only);
			}

			void start_destructibles(std::string& map_script)
			{
				auto* precache = find_script(get_map_script_name() + "_precache.gsc");
				if (!precache || !decompile_script(precache).contains("add_destructible_type_function"))
				{
					return;
				}

				auto* destructible = find_script("common_scripts/_destructible.gsc");
				if (!destructible)
				{
					ZONETOOL_WARNING("destructibles of \"%s\" are static, common_scripts/_destructible is missing", filesystem::get_fastfile().data());
					return;
				}

				dump(destructible);
				start_common_script(map_script, "_destructible");
			}

			void dump_as_gsc(ScriptFile* asset)
			{
				const auto name = convert_name(asset->name);
				auto decompiled_data = decompile_script(asset);

				fixup_script(decompiled_data);
				if (name == get_map_script_name() + ".gsc")
				{
					start_destructibles(decompiled_data);
					start_common_script(decompiled_data, "_dynamic_world"); // not in the h1 _load
				}

				filesystem::file file(name);
				file.open("wb");
				file.write(decompiled_data.data(), decompiled_data.size());
				file.close();
			}

			std::string get_map_dvar(const std::string& name, const std::string& default_value)
			{
				auto* map_script = find_script(get_map_script_name() + ".gsc");
				const auto script = map_script ? decompile_script(map_script) : std::string();

				const auto find_last = [&](const std::string& format) -> std::optional<std::string>
				{
					const std::regex expression(std::vformat(format, std::make_format_args(name)), std::regex::icase);
					std::optional<std::string> value;
					for (std::sregex_iterator i(script.begin(), script.end(), expression), end; i != end; ++i)
					{
						value = (*i)[1].str();
					}
					return value;
				};

				const auto new_gen = find_last(R"re(setdvar_cg_ng\( "{}", [^,]+, "?([0-9.]+)"? \))re"); // pc uses the second value
				const auto value = new_gen ? new_gen : find_last(R"re(setdvar\( "{}", "?([0-9.]+)"? \))re");
				return value.value_or(default_value);
			}

			void dump(ScriptFile* asset)
			{
				dump_as_gsc(asset);

				remove_csv_row("scriptfile", asset->name);
				add_csv_row("rawfile", convert_name(asset->name));
			}
		}
	}
}