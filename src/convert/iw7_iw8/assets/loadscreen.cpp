#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "loadscreen.hpp"
#include "rawfile.hpp"

#include <iw8/assets/stringtable.hpp>
#include <iw8/zone/loader.hpp>

#include <io/game_files.hpp>
#include <utils/flags.hpp>
#include <xfile/oodle.hpp>

namespace zonetool::iw7::converter::iw8::loadscreen
{
	namespace
	{
		namespace target = zonetool::iw8;

		constexpr auto map_table = "mp/mapinfo.csv";

		const GfxImage* find_image(const std::string& name)
		{
			return static_cast<const GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, name));
		}

		std::string get_arena_value(const std::string& map, const std::string& key)
		{
			const auto* arena = static_cast<const RawFile*>(db_find_asset(ASSET_TYPE_RAWFILE, "mp/basemaps.arena"));
			if (!arena)
			{
				return {};
			}

			const auto text = rawfile::read_text(arena);
			const std::regex entry("\\bmap\\s+\"" + map + "\"[^}]*\\b" + key + "\\s+\"([^\"]+)\"");
			std::smatch match;
			return std::regex_search(text, match, entry) ? match[1].str() : std::string{};
		}

		const GfxImage* find_arena_image(const std::string& map)
		{
			const auto name = get_arena_value(map, "mapimage");
			return name.empty() ? nullptr : find_image(name);
		}

		std::string get_readable_name(const std::string& map)
		{
			auto name = map.starts_with("mp_") || map.starts_with("cp_") ? map.substr(3) : map;
			if (name.ends_with("_iw"))
			{
				name.resize(name.size() - 3);
			}

			auto is_word_start = true;
			for (auto& character : name)
			{
				character = character == '_' ? ' ' : character;
				character = is_word_start ? static_cast<char>(std::toupper(character)) : character;
				is_word_start = character == ' ';
			}

			return name;
		}

		std::string get_title(const std::string& source_map)
		{
			const auto key = get_arena_value(source_map, "longname");
			const auto* entry = key.empty() ? nullptr : static_cast<const LocalizeEntry*>(db_find_asset(ASSET_TYPE_LOCALIZE_ENTRY, key));
			return entry && entry->value && *entry->value ? entry->value : get_readable_name(source_map);
		}

		std::string get_game_types(const std::string& source_map)
		{
			static const std::unordered_set<std::string> iw8_game_types
			{
				"conf", "ctf", "dd", "dm", "dom", "grind", "grnd", "gun", "infect", "koth", "sd", "siege", "war",
			};

			std::string result{};
			std::istringstream stream(get_arena_value(source_map, "gametype"));
			for (std::string type; stream >> type;)
			{
				if (iw8_game_types.contains(type))
				{
					result += (result.empty() ? "" : " ") + type;
				}
			}

			return result.empty() ? "dm dom war" : result;
		}

		void dump_arena(const std::string& source_map, const std::string& map, const std::string& image)
		{
			const auto is_cp = map.starts_with("cp_");
			const auto title = get_title(source_map);

			filesystem::file file(map + ".arena");
			file.open("wb");
			file.write(std::format("{{\n\tmap\t\t\"{}\"\n\tlongname\t\"{}\"\n\tgametype\t\"{}\"\n\tdefaultgametype\t\"{}\"\n"
				"\tdescription\t\"{}\"\n\tmapimage\t\"{}\"\n\tmapvoteimage\t\"{}\"\n\tmappack\t\t\"0\"\n\twegame\t\t\"1\"\n}}\n",
				map, title, is_cp ? "Aliens cp_strike cp_survival" : get_game_types(source_map), is_cp ? "cp_survival" : "war",
				title, image, image));
			file.close();
		}

		const GfxImage* find_map_image(const std::string& source_map)
		{
			const auto* image = find_image("loadscreen_" + source_map);
			return image ? image : find_arena_image(source_map);
		}

		std::string get_map_name(const std::string& source_map)
		{
			return utils::flags::get_flag("iw8_map_name").value_or(source_map);
		}

		std::string get_image_name(const std::string& map)
		{
			return std::format("loading_{}_bg", map);
		}

		const char* get_cell(const target::StringTable* table, const int row, const int column)
		{
			return table->strings[table->cellIndices[row * table->columnCount + column]];
		}

		bool dump_map_table(const std::string& map, std::string& image_name)
		{
			xfile::oodle::load(iw8_folder());
			auto previous_files = game_files::exchange(game_files::open_casc(iw8_folder()));
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

			const auto path = game_files::find_zone("code_post_gfx");
			if (!path)
			{
				return false;
			}

			const auto database = db_create();
			db_scope scope(*database);
			const auto zone = target::load_zone(*path);
			auto* table = static_cast<target::StringTable*>(db_find_asset(target::ASSET_TYPE_STRINGTABLE, map_table));
			constexpr auto image_column = 22; // loadingImage (luashared/csvutils.lua)
			if (!table || table->columnCount <= image_column)
			{
				return false;
			}

			target::string_table::dump(table);
			for (auto row = 0; row < table->rowCount; row++)
			{
				if (map == get_cell(table, row, 0))
				{
					image_name = get_cell(table, row, image_column);
					return !image_name.empty();
				}
			}

			filesystem::file file(map_table);
			file.open("ab");
			file.write(map + std::string(image_column, ',') + image_name + "\n");
			file.close();
			return true;
		}
	}

	bool is_map(const std::string& zone_name)
	{
		return zone_name.starts_with("mp_") || zone_name.starts_with("cp_");
	}

	void dump_image(const std::string& source_map)
	{
		const auto* image = find_map_image(source_map);
		const auto name = get_image_name(get_map_name(source_map));
		if (image && gfximage::dump_loadscreen(image, name))
		{
			add_csv_row("image", name);
		}
	}

	void dump_zone(const std::string& source_map)
	{
		const auto* image = find_map_image(source_map);
		if (!image)
		{
			return;
		}

		const auto map = get_map_name(source_map);
		const auto zone_name = map + "_load";
		const auto source_zone = filesystem::get_fastfile();
		filesystem::set_fastfile(zone_name);
		const auto _ = gsl::finally([&source_zone] { filesystem::set_fastfile(source_zone); });

		auto image_name = get_image_name(map);
		if (!dump_map_table(map, image_name))
		{
			ZONETOOL_WARNING("IW8 table \"%s\" has no load screen for \"%s\", the load zone is left out", map_table, map.data());
			return;
		}

		if (!gfximage::dump_loadscreen(image, image_name))
		{
			return;
		}

		add_csv_row("stringtable", map_table);
		add_csv_row("image", image_name);
		write_csv(zone_name);
		dump_arena(source_map, map, image_name);
		ZONETOOL_INFO("Load zone \"%s\" dumped from image \"%s\"", zone_name.data(), image->name);
	}
}
