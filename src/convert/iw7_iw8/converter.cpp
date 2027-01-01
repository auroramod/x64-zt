#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>
#include <io/game_files.hpp>
#include <progress.hpp>

namespace zonetool::iw7::converter::iw8
{
	namespace
	{
		std::mutex csv_mutex;
		std::vector<std::string> csv_rows;
		std::unordered_set<std::string> csv_row_set;
		std::mutex dumped_mutex;
		std::unordered_set<std::string> dumped_assets;
		std::filesystem::path target_folder;
	}

	const std::filesystem::path& iw8_folder()
	{
		if (target_folder.empty())
		{
			throw std::runtime_error("IW8 game folder is not set");
		}

		return target_folder;
	}

	void set_iw8_folder(const std::filesystem::path& folder)
	{
		target_folder = folder;
	}

	void add_csv_row(const std::string_view type, const std::string_view name)
	{
		auto row = std::format("{},{}", type, name);
		std::lock_guard lock(csv_mutex);
		if (csv_row_set.emplace(row).second)
		{
			csv_rows.emplace_back(std::move(row));
		}
	}

	bool mark_dumped(const XAssetType type, const std::string_view name)
	{
		std::lock_guard lock(dumped_mutex);
		return dumped_assets.emplace(std::format("{},{}", static_cast<int>(type), name)).second;
	}

	void write_csv(const std::string& zone_name)
	{
		{
			std::lock_guard lock(dumped_mutex);
			dumped_assets.clear();
		}

		std::lock_guard lock(csv_mutex);
		if (csv_rows.empty())
		{
			return;
		}

		std::ranges::stable_sort(csv_rows, {}, [](const std::string& row)
		{
			return row.starts_with("require,") ? 0 : row.contains(",,") ? 1 : 2;
		});

		std::string text;
		text.reserve(csv_rows.size() * 48);
		for (const auto& row : csv_rows)
		{
			text += row + "\n";
		}

		filesystem::file csv(zone_name + ".csv");
		csv.open("wb");
		csv.write(text);
		csv.close();
		csv_rows.clear();
		csv_row_set.clear();
	}
}

namespace zonetool::convert::iw7_iw8
{
	namespace
	{
		std::vector<zonetool::iw7::Material*> zone_materials;

		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw7;
			namespace target = zonetool::iw7::converter::iw8;

			switch (type)
			{
			case source::ASSET_TYPE_XMODEL:
				target::xmodel::dump(header_as<source::XModel>(header));
				break;
			case source::ASSET_TYPE_MATERIAL:
				zone_materials.push_back(header_as<source::Material>(header));
				break;
			case source::ASSET_TYPE_TRACER:
				target::tracer::dump(header_as<source::TracerDef>(header));
				break;
			case source::ASSET_TYPE_VFX:
				target::vfx::dump(header_as<source::ParticleSystemDef>(header));
				break;
			case source::ASSET_TYPE_PHYSICS_FX_PIPELINE:
				target::physics_fx::dump(header_as<source::PhysicsFXPipeline>(header));
				break;
			case source::ASSET_TYPE_PHYSICS_FX_SHAPE:
				target::physics_fx::dump(header_as<source::PhysicsFXShape>(header));
				break;
			case source::ASSET_TYPE_XANIMPARTS:
				target::xanim::dump(header_as<source::XAnimParts>(header));
				break;
			case source::ASSET_TYPE_ANIM_PACKAGE:
				target::animpackage::dump(header_as<source::WeaponAnimPackage>(header));
				break;
			case source::ASSET_TYPE_WEAPON:
				target::weapon::dump(header_as<source::WeaponCompleteDef>(header));
				break;
			case source::ASSET_TYPE_COMWORLD:
				target::comworld::dump(header_as<source::ComWorld>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS:
				target::mapents::dump(header_as<source::MapEnts>(header));
				break;
			case source::ASSET_TYPE_CLIPMAP:
				target::clipmap::dump(header_as<source::clipMap_t>(header));
				break;
			case source::ASSET_TYPE_LIGHT_DEF:
				target::lightdef::dump(header_as<source::GfxLightDef>(header));
				break;
			case source::ASSET_TYPE_GLASSWORLD:
				target::glassworld::dump(header_as<source::GlassWorld>(header));
				break;
			case source::ASSET_TYPE_GFXWORLD:
				target::gfxworld::dump(header_as<source::GfxWorld>(header));
				break;
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(header_as<source::FxWorld>(header));
				break;
			case source::ASSET_TYPE_IMPACT_FX:
				target::impactfx::dump(header_as<source::FxImpactTable>(header));
				break;
			case source::ASSET_TYPE_SCRIPTABLE:
				target::scriptable::dump(header_as<source::ScriptableDef>(header));
				break;
			case source::ASSET_TYPE_SOUND_BANK:
				target::map_sound::dump(header_as<source::SndBank>(header));
				break;
			case source::ASSET_TYPE_RAWFILE:
				target::rawfile::dump(header_as<source::RawFile>(header));
				break;
			case source::ASSET_TYPE_PATHDATA:
				target::pathdata::dump(header_as<source::PathData>(header));
				break;
			case source::ASSET_TYPE_NAVMESH:
				target::navmesh::dump(header_as<source::NavMeshData>(header));
				break;
			case source::ASSET_TYPE_NET_CONST_STRINGS:
				target::netconststrings::dump(header_as<source::NetConstStrings>(header));
				break;
			default:
				break;
			}
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw7::converter::iw8::set_iw8_folder(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			if (!zone_materials.empty())
			{
				progress_bar progress("Converting iw7->iw8 materials", zone_materials.size(), "materials");
				for (const auto material : zone_materials)
				{
					zonetool::iw7::converter::iw8::material::dump(material);
					progress.advance();
				}
				progress.finish();
			}
			zone_materials.clear();

			zonetool::iw7::converter::iw8::netconststrings::dump_missing_level_strings();
			zonetool::iw7::converter::iw8::sound::dump_weapon_bank(zone_name);
			const auto is_map = zonetool::iw7::converter::iw8::loadscreen::is_map(zone_name);
			const auto is_load_zone = zone_name.ends_with("_load");
			if (is_map && !is_load_zone)
			{
				zonetool::iw7::converter::iw8::loadscreen::dump_image(zone_name);
			}
			zonetool::iw7::converter::iw8::write_csv(zone_name);
			if (is_map)
			{
				zonetool::iw7::converter::iw8::loadscreen::dump_zone(is_load_zone ? zone_name.substr(0, zone_name.size() - 5) : zone_name);
			}
			zonetool::iw7::converter::iw8::gfximage::reset();
		}

		std::vector<std::string> required_zones(const std::string& zone_name)
		{
			std::vector<std::string> zones{"code_post_gfx", "global_core_mp", "techsets_global_core_mp", "techsets_common", "common", "common_core_mp", "techsets_common_core_mp", "common_mp"};
			if (!zone_name.starts_with("techsets_"))
			{
				zones.emplace_back("techsets_" + zone_name);
			}

			const std::string view_prefix = "mp_weapon_view_";
			if (zone_name.starts_with(view_prefix))
			{
				zones.emplace_back("mp_weapon_world_" + zone_name.substr(view_prefix.size()));
			}
			else if (zonetool::iw7::converter::iw8::loadscreen::is_map(zone_name) && !zone_name.ends_with("_load"))
			{
				if (game_files::find_zone(zone_name + "_load"))
				{
					zones.emplace_back(zone_name + "_load");
				}
				else
				{
					zones.emplace(zones.begin(), "ui");
				}
			}

			return zones;
		}
	}

	const converter& definition()
	{
		static const converter iw7_iw8
		{
			.source = "iw7",
			.target = "iw8",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw7_iw8;
	}
}
