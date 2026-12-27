#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

namespace zonetool::iw8::converter::h1
{
	namespace
	{
		std::vector<std::string> csv_rows;
		std::unordered_set<std::string> dumped_assets;
	}

	void add_csv_row(const std::string_view type, const std::string_view name, const bool referenced)
	{
		auto row = std::format("{},{}{}", type, referenced ? "," : "", name);
		if (std::ranges::find(csv_rows, row) == csv_rows.end())
		{
			csv_rows.emplace_back(std::move(row));
		}
	}

	bool mark_dumped(const XAssetType type, const std::string_view name)
	{
		return dumped_assets.emplace(std::format("{},{}", static_cast<int>(type), name)).second;
	}

	void write_csv(const std::string& zone_name)
	{
		if (csv_rows.empty())
		{
			return;
		}

		std::string text;
		for (const auto& row : csv_rows)
		{
			text += row + "\n";
		}

		filesystem::file csv(zone_name + ".csv");
		csv.open("wb");
		csv.write(text);
		csv.close();
		csv_rows.clear();
	}
}

namespace zonetool::convert::iw8_h1
{
	namespace
	{
		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw8;
			namespace target = zonetool::iw8::converter::h1;

			switch (type)
			{
			case source::ASSET_TYPE_MATERIAL:
				target::material::dump(static_cast<source::Material*>(header));
				break;
			case source::ASSET_TYPE_XMODEL:
				target::xmodel::dump(static_cast<source::XModel*>(header));
				break;
			default:
				break;
			}
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw8::converter::h1::stock::set_h1_folder(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			zonetool::iw8::converter::h1::write_csv(zone_name);
			zonetool::iw8::converter::h1::techset::clear();
			zonetool::iw8::converter::h1::stock::clear();
		}

		std::vector<std::string> required_zones(const std::string& zone_name)
		{
			std::vector<std::string> zones{"global_mp", "global_stream_mp", "common", "common_core_mp", "common_base_mp", "common_mp", "techsets_common",
				"techsets_common_mp", "techsets_common_base_mp", "techsets_common_core_mp", "techsets_global_stream_mp", "code_post_gfx"};
			if (zone_name.starts_with("techsets_"))
			{
				zones.emplace_back(zone_name.substr(9));
			}
			else
			{
				zones.emplace_back("techsets_" + zone_name);
				zones.emplace_back("ww_" + zone_name);
			}

			return zones;
		}
	}

	const converter& definition()
	{
		static const converter iw8_h1
		{
			.source = "iw8",
			.target = "h1",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw8_h1;
	}
}
