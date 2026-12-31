#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>
#include <io/game_files.hpp>

namespace zonetool::iw9::converter::jup
{
	namespace
	{
		std::mutex csv_mutex;
		std::vector<std::string> csv_rows;
		std::unordered_set<std::string> csv_row_set;
		std::vector<std::string> loading_rows;
		std::filesystem::path target_folder;
	}

	const std::filesystem::path& jup_folder()
	{
		return target_folder;
	}

	void set_jup_folder(const std::filesystem::path& folder)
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

	void add_loading_asset(const std::string_view type, const std::string_view name)
	{
		std::lock_guard lock(csv_mutex);
		loading_rows.emplace_back(std::format("{},{}", type, name));
	}

	void write_loading_csv(const std::string& zone_name)
	{
		std::lock_guard lock(csv_mutex);
		if (loading_rows.empty())
		{
			return;
		}

		auto text = std::format("{},{}\n", zonetool::jup::type_to_string(zonetool::jup::ASSET_TYPE_KEY_VALUE_PAIRS), keyvaluepairs::dump_zone("load_" + zone_name));
		for (const auto& row : loading_rows)
		{
			if (csv_row_set.contains(row))
			{
				text += row + "\n";
			}
		}

		filesystem::file csv("load_" + zone_name + ".csv");
		csv.open("wb");
		csv.write(text);
		csv.close();
		loading_rows.clear();
	}

	void write_csv(const std::string& zone_name)
	{
		std::lock_guard lock(csv_mutex);
		if (csv_rows.empty())
		{
			return;
		}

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

namespace zonetool::convert::iw9_jup
{
	namespace
	{
		std::map<std::int32_t, std::size_t> skipped_types;
		bool dumped_world = false;
		bool dumped_mapinfo = false;

		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw9;
			namespace target = zonetool::iw9::converter::jup;

			switch (type)
			{
#define CONVERT_SAME_LAYOUT(type_, class_, struct_) \
			case source::type_: \
				target::same_layout::dump<zonetool::jup::class_, zonetool::jup::struct_>(header_as<source::struct_>(header), zonetool::jup::type_); \
				break;
			IW9_JUP_SAME_LAYOUT_ASSETS(CONVERT_SAME_LAYOUT)
#undef CONVERT_SAME_LAYOUT
			case source::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<source::GfxImage>(header));
				break;
			case source::ASSET_TYPE_IMPACTTYPETOIMPACTFXTABLE:
				target::impactfx::dump(header_as<source::ImpactTypeToImpactFxTable>(header));
				break;
			case source::ASSET_TYPE_MATERIAL:
				target::material::dump(header_as<source::Material>(header));
				break;
			case source::ASSET_TYPE_XMODEL_SURFS:
				target::xsurface::dump(header_as<source::XModelSurfs>(header));
				break;
			case source::ASSET_TYPE_XANIMPARTS:
				target::xanim::dump(header_as<source::XAnimParts>(header));
				break;
			case source::ASSET_TYPE_PHYSICSASSET:
				target::physics::dump(header_as<source::PhysicsAsset>(header));
				break;
			case source::ASSET_TYPE_PHYSICS_FX_SHAPE:
				target::physics::dump(header_as<source::PhysicsFXShape>(header));
				break;
			case source::ASSET_TYPE_PHYSICS_SFX_EVENT_ASSET:
				target::physics::dump(header_as<source::PhysicsSFXEventAsset>(header));
				break;
			case source::ASSET_TYPE_NET_CONST_STRINGS:
				target::netconststrings::dump(header_as<source::NetConstStrings>(header));
				break;
			case source::ASSET_TYPE_COLLISION_TILE:
				target::collisiontile::dump(header_as<source::CollisionTile>(header));
				break;
			case source::ASSET_TYPE_COMWORLD:
				target::comworld::dump(header_as<source::ComWorld>(header));
				target::collisiontile::dump_map_tile(header_as<source::ComWorld>(header)->name);
				target::netconststrings::dump_jup_level_tables();
				break;
			case source::ASSET_TYPE_DECAL_VOLUME_MATERIAL:
				target::decalvolumematerial::dump(header_as<source::GfxDecalVolumeMaterial>(header));
				break;
			case source::ASSET_TYPE_CLIPMAP:
				target::clipmap::dump(header_as<source::clipMap_t>(header));
				break;
			case source::ASSET_TYPE_KEY_VALUE_PAIRS:
				target::keyvaluepairs::dump(header_as<source::KeyValuePairs>(header));
				break;
			case source::ASSET_TYPE_LIGHT_DEF:
				target::lightdef::dump(header_as<source::GfxLightDef>(header));
				break;
			case source::ASSET_TYPE_MAPINFO:
				target::mapinfo::dump(header_as<source::MapInfo>(header));
				dumped_mapinfo = true;
				break;
			case source::ASSET_TYPE_MAP_ENTS:
				target::mapents::dump(header_as<source::MapEnts>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS_TRZONE:
				target::mapents::dump(header_as<source::MapEntsTrZone>(header));
				break;
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(header_as<source::FxWorld>(header));
				break;
			case source::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE:
				target::fxworld::dump(header_as<source::FxWorldTransientZone>(header));
				break;
			case source::ASSET_TYPE_GFXWORLD:
				target::gfxworld::dump(header_as<source::GfxWorld>(header));
				dumped_world = true;
				break;
			case source::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE:
				target::gfxworld::dump(header_as<source::GfxWorldTransientZone>(header));
				break;
			case source::ASSET_TYPE_STREAMING_INFO:
				target::streaminginfo::dump(header_as<source::StreamingInfo>(header));
				break;
			case source::ASSET_TYPE_SCRIPTABLE:
				target::scriptable::dump(header_as<source::ScriptableDef>(header));
				break;
			case source::ASSET_TYPE_SNDASSET:
				target::sound::dump(header_as<source::SndAsset>(header));
				break;
			case source::ASSET_TYPE_SOUND_BANK:
				target::sound::dump(header_as<source::SndBank>(header));
				break;
			case source::ASSET_TYPE_SOUND_BANK_TRANSIENT:
				target::sound::dump(header_as<source::SndBankTransient>(header));
				break;
			case source::ASSET_TYPE_VFX:
				target::vfx::dump(header_as<source::ParticleSystemDef>(header));
				break;
			case source::ASSET_TYPE_XMODEL:
				target::xmodel::dump(header_as<source::XModel>(header));
				break;
			case source::ASSET_TYPE_RAWFILE:
				if (const auto rawfile = header_as<source::RawFile>(header); target::pathdata::is_ttlos(rawfile))
				{
					target::pathdata::dump_ttlos(rawfile);
				}
				else
				{
					target::same_layout::dump<zonetool::jup::rawfile, zonetool::jup::RawFile>(rawfile, zonetool::jup::ASSET_TYPE_RAWFILE);
				}
				break;
			case source::ASSET_TYPE_PATHDATA:
				target::pathdata::dump(header_as<source::PathData>(header));
				break;
			case source::ASSET_TYPE_AIMARKUP:
				target::pathdata::dump(header_as<source::AIMarkup>(header));
				break;
			case source::ASSET_TYPE_NAVMESH:
				target::navmesh::dump(header_as<source::NavMeshData>(header));
				break;
			case source::ASSET_TYPE_TACGRAPH:
				target::tacticalgraph::dump(header_as<source::TacticalGraphData>(header));
				break;
			case source::ASSET_TYPE_XANIM_DYNAMICBONES:
				target::dynamicbones::dump(header_as<source::XAnimDynamicBones>(header));
				break;
			case source::ASSET_TYPE_HWCONFIG:
				target::hwconfig::dump(header_as<source::HwConfig>(header));
				break;
			case source::ASSET_TYPE_ST_TERRAIN:
				target::stterrain::dump(header_as<source::StTerrain>(header));
				break;
			case source::ASSET_TYPE_VHMDATA:
				target::stterrain::dump(header_as<source::VHMData>(header));
				break;
			case source::ASSET_TYPE_WATERVIS:
				target::fxworld::dump(header_as<source::WaterVis>(header));
				break;
			default:
				skipped_types[type]++;
				break;
			}
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw9::converter::jup::set_jup_folder(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			for (const auto& [type, count] : skipped_types)
			{
				ZONETOOL_WARNING("%zu %s assets are not converted to JUP", count, zonetool::iw9::type_to_string(static_cast<zonetool::iw9::XAssetType>(type)));
			}

			skipped_types.clear();
			if (dumped_world && !dumped_mapinfo)
			{
				zonetool::iw9::converter::jup::mapinfo::dump_fallback(zone_name);
			}

			dumped_world = false;
			dumped_mapinfo = false;
			zonetool::iw9::converter::jup::material::dump_control_techsets();
			zonetool::iw9::converter::jup::write_loading_csv(zone_name);
			zonetool::iw9::converter::jup::write_csv(zone_name);
		}

		std::vector<std::string> required_zones(const std::string& zone_name)
		{
			if (zone_name.starts_with("techsets_"))
			{
				return {};
			}

			if (zone_name.starts_with("srv_") || zone_name.starts_with("ww_") || zone_name.starts_with("eng_") || zone_name.starts_with("load_"))
			{
				return {"global_shared_mp", "ingame_shared_mp"};
			}

			std::vector<std::string> zones{"ingame", "techsets_global", "global_shared_mp", "ingame_shared_mp", "techsets_" + zone_name, "ww_" + zone_name, "eng_" + zone_name};
			if (game_files::find_zone("load_" + zone_name))
			{
				zones.emplace_back("load_" + zone_name);
			}

			return zones;
		}
	}

	const converter& definition()
	{
		static const converter iw9_jup
		{
			.source = "iw9",
			.target = "jup",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw9_jup;
	}
}
