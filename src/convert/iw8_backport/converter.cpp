#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>
#include <iw8/zone/loader.hpp>

#include <utils/io.hpp>
#include <utils/string.hpp>
#include <xfile/oodle.hpp>

namespace zonetool::iw8::converter::backport
{
	namespace
	{
		std::vector<std::string> csv_rows;
		std::unordered_set<std::string> removed_csv_rows;
		std::unordered_map<std::string, std::string> renamed_csv_rows;
		std::filesystem::path game_folder;

		std::string row_type(const std::string& row)
		{
			return row.substr(0, row.find(','));
		}

		std::string unreferenced_row(const std::string& row)
		{
			const auto type = row_type(row);
			return row.starts_with(type + ",,") ? type + "," + row.substr(type.size() + 2) : row;
		}

		bool is_target_row(const std::string& row)
		{
			const auto type = row_type(row);
			return type == "techset" || type == "vertexshader" || type == "hullshader" || type == "domainshader" || type == "pixelshader";
		}

		int csv_row_order(const std::string& row)
		{
			const auto type = row_type(row);
			if (type == "vertexshader" || type == "hullshader" || type == "domainshader" || type == "pixelshader")
			{
				return 0;
			}
			if (type == "techset")
			{
				return 1;
			}
			if (type == "image")
			{
				return 2;
			}
			if (type == "material")
			{
				return 3;
			}
			if (type == "xmodelsurfs" || type == "physicsfxshape" || type == "physicsasset" || type == "footstepvfx")
			{
				return 4;
			}
			if (type == "xmodel")
			{
				return 5;
			}
			if (type == "scriptable")
			{
				return 6;
			}
			return 7;
		}

		bool is_asset_insert_point(const std::string& row)
		{
			const auto type = row_type(row);
			return is_target_row(row) || type == "image" || type == "material" || type == "xmodelsurfs" || type == "xmodel" || type == "scriptable" || type == "gfxworld" || type == "stterrain";
		}
	}

	const std::filesystem::path& target_folder()
	{
		if (game_folder.empty())
		{
			throw std::runtime_error("IW8 1.20 game folder is not set");
		}

		return game_folder;
	}

	void set_target_folder(const std::filesystem::path& folder)
	{
		game_folder = folder;
	}

	std::unique_ptr<game_files::source> open_target_files()
	{
		const auto& folder = target_folder();
		xfile::oodle::load(folder);
		if (std::filesystem::is_directory(folder / "Data"))
		{
			return game_files::open_casc(folder);
		}

		return game_files::open_folder(folder / "zone");
	}

	void for_each_zone_asset(const std::string& zone_name, const XAssetType type, const std::function<void(void*)>& callback)
	{
		const auto path = game_files::find_zone(zone_name);
		if (!path)
		{
			ZONETOOL_WARNING("Zone \"%s\" is missing", zone_name.data());
			return;
		}

		const auto database = db_create();
		db_scope scope(*database);
		const auto zone = load_zone(*path);
		for (const auto& asset : zone->assets)
		{
			if (!asset.referenced && asset.type == type)
			{
				callback(asset.header);
			}
		}
	}

	void rename_csv_row(const std::string_view type, const std::string_view from, const std::string_view to)
	{
		renamed_csv_rows[std::format("{},{}", type, from)] = std::format("{},{}", type, to);
	}

	void add_csv_row(const std::string_view type, const std::string_view name)
	{
		static std::unordered_set<std::string> csv_row_set;
		if (csv_rows.empty())
		{
			csv_row_set.clear();
		}
		auto row = std::format("{},{}", type, name);
		if (csv_row_set.emplace(row).second)
		{
			csv_rows.emplace_back(std::move(row));
		}
	}

	void remove_csv_row(const std::string_view type, const std::string_view name)
	{
		removed_csv_rows.insert(std::format("{},{}", type, name));
	}

	void write_csv(const std::string& zone_name)
	{
		std::string source;
		utils::io::read_file(filesystem::get_dump_path() + zone_name + ".iw8.csv", &source);
		if (source.empty() && csv_rows.empty())
		{
			return;
		}

		std::ranges::stable_sort(csv_rows, {}, csv_row_order);

		std::string text;
		auto inserted = false;
		const auto append_target_rows = [&]
		{
			for (const auto& target_row : csv_rows)
			{
				text += target_row + "\n";
			}
			inserted = true;
		};

		const std::unordered_set<std::string> csv_row_lookup(csv_rows.begin(), csv_rows.end());
		for (auto row : utils::string::split(source, '\n'))
		{
			if (!row.empty() && row.back() == '\r')
			{
				row.pop_back();
			}

			if (row.empty() || removed_csv_rows.contains(row) || csv_row_lookup.contains(row) || csv_row_lookup.contains(unreferenced_row(row)))
			{
				continue;
			}

			if (!inserted && is_asset_insert_point(row))
			{
				append_target_rows();
			}

			if (const auto renamed = renamed_csv_rows.find(row); renamed != renamed_csv_rows.end())
			{
				row = renamed->second;
			}

			if (!is_target_row(row))
			{
				text += row + "\n";
			}
		}

		if (!inserted)
		{
			append_target_rows();
		}

		filesystem::file csv(zone_name + ".csv");
		csv.open("wb");
		csv.write(text);
		csv.close();
		csv_rows.clear();
		removed_csv_rows.clear();
		renamed_csv_rows.clear();
	}
}

namespace zonetool::convert::iw8_backport
{
	namespace
	{
		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace target = zonetool::iw8::converter::backport;

			switch (type)
			{
			case zonetool::iw8::ASSET_TYPE_MATERIAL:
				target::material::dump(header_as<zonetool::iw8::Material>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<zonetool::iw8::GfxImage>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_AI_ANIM_SET:
				target::animset::dump(header_as<zonetool::iw8::Animset>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_SCRIPTFILE:
				target::scriptfile::dump(header_as<zonetool::iw8::ScriptFile>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_XANIMPARTS:
				target::animtree::dump_anim(header_as<zonetool::iw8::XAnimParts>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_SCRIPTABLE:
				target::animtree::dump_scriptable(header_as<zonetool::iw8::ScriptableDef>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_WEAPON:
				target::weapon::dump(header_as<zonetool::iw8::WeaponCompleteDef>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_GFXWORLD:
				target::gfxworld::dump(header_as<zonetool::iw8::GfxWorld>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE:
				target::gfxworld::dump_transient_zone(header_as<zonetool::iw8::GfxWorldTransientZone>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_ST_TERRAIN:
				target::stterrain::dump(header_as<zonetool::iw8::StTerrain>(header));
				break;
			case zonetool::iw8::ASSET_TYPE_STREAMING_INFO:
				target::common_refs::note_streaming_info(header_as<zonetool::iw8::StreamingInfo>(header));
				zonetool::iw8::dump_asset(static_cast<zonetool::iw8::XAssetType>(type), header);
				break;
			case zonetool::iw8::ASSET_TYPE_NET_CONST_STRINGS:
				if (header_as<zonetool::iw8::NetConstStrings>(header)->stringType == zonetool::iw8::NETCONSTSTRINGTYPE_WEAPON)
				{
					target::weapon::dump_net_const_strings(header_as<zonetool::iw8::NetConstStrings>(header));
				}
				else
				{
					target::animtree::dump_net_const_strings(header_as<zonetool::iw8::NetConstStrings>(header));
				}
				break;
			case zonetool::iw8::ASSET_TYPE_TECHNIQUE_SET:
			case zonetool::iw8::ASSET_TYPE_VERTEXSHADER:
			case zonetool::iw8::ASSET_TYPE_HULLSHADER:
			case zonetool::iw8::ASSET_TYPE_DOMAINSHADER:
			case zonetool::iw8::ASSET_TYPE_PIXELSHADER:
				break;
			default:
				zonetool::iw8::dump_asset(static_cast<zonetool::iw8::XAssetType>(type), header);
				break;
			}
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw8::converter::backport::set_target_folder(target_game_path);
			zonetool::iw8::converter::backport::techset::load_catalog();
		}

		void finish(const std::string& zone_name)
		{
			zonetool::iw8::converter::backport::scriptfile::dump_pending();
			zonetool::iw8::converter::backport::animtree::dump_pending();
			zonetool::iw8::converter::backport::animset::dump_pending();
			zonetool::iw8::converter::backport::weapon::dump_pending();
			zonetool::iw8::converter::backport::common_refs::dump_missing(zone_name);
			zonetool::iw8::converter::backport::material::dump_pending();
			zonetool::iw8::converter::backport::techset::dump_used();
			zonetool::iw8::converter::backport::write_csv(zone_name);
		}
	}

	const converter& definition()
	{
		static const converter backport
		{
			.source = "iw8",
			.target = "iw8",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
		};

		return backport;
	}
}
