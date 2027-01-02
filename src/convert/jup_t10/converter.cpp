#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>
#include <io/game_files.hpp>
#include <jup/zone/loader.hpp>

namespace zonetool::t10
{
	const game& definition();
}

namespace zonetool::jup::converter::t10
{
	namespace
	{
		std::mutex csv_mutex;
		std::vector<std::string> csv_rows;
		std::unordered_set<std::string> csv_row_set;
		std::vector<std::pair<std::string, std::string>> server_assets;
		std::vector<std::string> loading_rows;
		std::filesystem::path target_folder;

		int csv_type_tier(const std::string_view type)
		{
			if (type == "image" || type == "rawfile" || type == "stringtable" || type == "keyvaluepairs" ||
				type == "netconststrings" || type == "xanimcurve" || type == "fogspline" || type == "iesprofile" ||
				type == "lightstate" || type == "xmodelsurfs" || type == "xmodeldetailcollision" ||
				type == "physicsfxshape" || type == "physicssfxeventasset" || type == "decalvolumemask" ||
				type == "gfxumbratome" || type == "edgelist" || type == "collisiontile" || type == "techset" ||
				type == "sndasset" || type == "dynamicbones" || type == "xanim")
			{
				return 0;
			}
			if (type == "lightdef" || type == "decalvolumematerial" || type == "physicsasset" ||
				type == "soundbank" || type == "soundbanktransient" || type == "gradingclut" || type == "volumetriccloud" ||
				type == "volumetricheightmap" || type == "vhmdata" || type == "vtmdata")
			{
				return 1;
			}
			if (type == "material")
			{
				return 2;
			}
			if (type == "xmodel" || type == "scriptbrushmodel")
			{
				return 3;
			}
			if (type == "mayhem" || type == "xcompositemodel")
			{
				return 4;
			}
			if (type == "particlesystem")
			{
				return 5;
			}
			if (type == "scriptable" || type == "watersystem" || type == "watervis" || type == "surfacefx" ||
				type == "impacttypetoimpactfxtable")
			{
				return 6;
			}
			if (type == "glass_map" || type == "com_map" || type == "fx_map_trzone" || type == "gfx_map_trzone" || type == "stterrain" ||
				type == "map_ents_trzone" || type == "dynentitylist" || type == "map_game_objects" ||
				type == "map_fx_objects")
			{
				return 7;
			}
			if (type == "gfx_map" || type == "fx_map" || type == "map_ents")
			{
				return 8;
			}
			if (type == "col_map")
			{
				return 9;
			}
			if (type == "streaminginfo")
			{
				return 10;
			}

			return 11;
		}
	}

	void write_text(const std::string& name, const std::string& text)
	{
		filesystem::file file(name);
		file.open("wb");
		file.write(text);
		file.close();
	}

	const std::filesystem::path& t10_folder()
	{
		return target_folder;
	}

	void set_t10_folder(const std::filesystem::path& folder)
	{
		target_folder = folder;
	}

	bool has_t10_zone(const std::string& name)
	{
		auto previous_files = game_files::exchange(zonetool::t10::definition().open_files(target_folder));
		const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });
		return game_files::find_zone(name).has_value();
	}

	t10_zone load_t10_zone(const std::string& name, const zonetool::t10::load_stop& stop)
	{
		auto previous_files = game_files::exchange(zonetool::t10::definition().open_files(target_folder));
		const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

		const auto path = game_files::find_zone(name);
		if (!path)
		{
			throw std::runtime_error(std::format("the T10 zone {} is missing", name));
		}

		t10_zone result{.db = db_create()};
		db_scope scope(*result.db);
		result.zone = zonetool::t10::load_zone(*path, stop);
		return result;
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

	bool has_csv_row(const std::string_view type, const std::string_view name)
	{
		std::lock_guard lock(csv_mutex);
		return csv_row_set.contains(std::format("{},{}", type, name));
	}

	void visit_common_assets(const XAssetType type, const std::function<bool()>& is_done, const std::function<void(void*)>& visit,
		const std::string_view zone_prefix)
	{
		for (const auto& zone_name : jup_common_zones)
		{
			if (is_done())
			{
				return;
			}

			const auto path = game_files::find_zone(std::string(zone_prefix) + zone_name);
			if (!path)
			{
				continue;
			}

			auto db = db_create();
			db_scope scope(*db);
			const auto zone = zonetool::jup::load_zone(*path);

			for (const auto& loaded : zone->assets)
			{
				if (!loaded.referenced && loaded.type == type)
				{
					visit(loaded.header);
				}
			}
		}
	}

	void add_server_asset(const std::string_view type, const std::string_view name)
	{
		server_assets.emplace_back(type, name);
	}

	bool has_server_asset(const std::string_view type, const std::string_view name)
	{
		return std::ranges::any_of(server_assets, [&](const auto& asset) { return asset.first == type && asset.second == name; });
	}

	std::vector<std::string> server_ttlos_assets;

	void add_server_ttlos(const std::string_view name)
	{
		server_ttlos_assets.emplace_back(name);
	}

	void write_server_csv(const std::string& zone_name)
	{
		if (server_assets.empty() && server_ttlos_assets.empty())
		{
			return;
		}

		auto text = std::format("{},{}\n", zonetool::t10::type_to_string(zonetool::t10::ASSET_TYPE_KEY_VALUE_PAIRS), keyvaluepairs::dump_zone("srv_" + zone_name));
		for (const auto& [type, name] : server_assets)
		{
			if (const auto rename = std::format("rename,{},{}\n", name, zone_name); !text.contains(rename))
			{
				text += rename;
			}

			text += std::format("{},{}\n", type, name);
		}

		for (const auto& name : server_ttlos_assets)
		{
			if (const auto row = std::format("{},{}\n", zonetool::t10::type_to_string(zonetool::t10::ASSET_TYPE_TTLOS), name); !text.contains(row))
			{
				text += std::format("rename,{},maps/mp/{}.visDistData\n", name, zone_name);
				text += row;
			}
		}

		write_text("srv_" + zone_name + ".csv", text);
		server_assets.clear();
		server_ttlos_assets.clear();
	}

	void write_companion_csvs(const std::string& zone_name)
	{
		for (const auto& companion : {"ww_" + zone_name, "eng_" + zone_name, "ens_" + zone_name,
			"ww_load_" + zone_name, "eng_load_" + zone_name, "ens_load_" + zone_name, "techsets_load_" + zone_name})
		{
			const auto kvp = keyvaluepairs::dump_zone(companion);
			write_text(companion + ".csv", std::format("{},{}\n", zonetool::t10::type_to_string(zonetool::t10::ASSET_TYPE_KEY_VALUE_PAIRS), kvp));
		}
	}

	void add_loading_asset(const std::string_view type, const std::string_view name)
	{
		loading_rows.emplace_back(std::format("{},{}", type, name));
	}

	bool is_loading_asset(const std::string_view type, const std::string_view name)
	{
		return std::ranges::contains(loading_rows, std::format("{},{}", type, name));
	}

	void write_loading_csv(const std::string& zone_name)
	{
		std::lock_guard lock(csv_mutex);
		if (loading_rows.empty())
		{
			return;
		}

		std::string text;
		for (const auto& row : loading_rows)
		{
			if (csv_row_set.erase(row))
			{
				std::erase(csv_rows, row);
				text += row + "\n";
			}
		}

		write_text("load_" + zone_name + ".csv", text);
		loading_rows.clear();
	}

	void write_csv(const std::string& zone_name)
	{
		std::lock_guard lock(csv_mutex);
		if (csv_rows.empty())
		{
			return;
		}

		std::ranges::stable_sort(csv_rows, [](const std::string& a, const std::string& b)
		{
			const auto type_of = [](const std::string& row) -> std::string_view
			{
				const auto comma = row.find(',');
				return comma == std::string::npos ? std::string_view(row) : std::string_view(row).substr(0, comma);
			};

			return csv_type_tier(type_of(a)) < csv_type_tier(type_of(b));
		});

		std::string text;
		text.reserve(csv_rows.size() * 48);
		for (const auto& row : csv_rows)
		{
			text += row + "\n";
		}

		write_text(zone_name + ".csv", text);
		csv_rows.clear();
		csv_row_set.clear();
	}
}

namespace zonetool::convert::jup_t10
{
	namespace
	{
		std::map<std::int32_t, std::size_t> skipped_types;
		bool dumped_world = false;
		bool linked_zones = false;
		std::string map_name;
		std::vector<std::string> transient_zones;

		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		template <typename World, typename Zone>
		std::size_t link_zones(const std::int32_t world_type, const std::int32_t zone_type, const zonetool::jup::TransientInfo& info)
		{
			auto linked = std::size_t{};
			db_enum_assets(world_type, [&](void* header)
			{
				auto& world = *header_as<World>(header);
				for (auto i = 0u; i < info.transientFileCount && i < std::size(world.transientZones); i++)
				{
					if (world.transientZones[i])
					{
						continue;
					}

					if (auto* zone = db_find_asset(zone_type, zonetool::jup::xhash_name(info.transientFiles[i].nameHash)))
					{
						world.transientZones[i] = header_as<Zone>(zone);
						world.transientZoneCount = std::max(world.transientZoneCount, i + 1);
						linked++;
					}
				}
			});
			return linked;
		}

		void link_transient_zones(const std::string& zone_name)
		{
			using namespace zonetool::jup;

			const auto* info = static_cast<const StreamingInfo*>(db_find_asset(ASSET_TYPE_STREAMING_INFO, xhash_name(xhash(zone_name))));
			if (!info || !info->transientInfo || !info->transientInfo->transientFiles)
			{
				ZONETOOL_ERROR("%s has %zu transient zones and no transient file list", zone_name.data(), transient_zones.size());
				return;
			}

			const auto gfx = link_zones<GfxWorld, GfxWorldTransientZone>(ASSET_TYPE_GFXWORLD, ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, *info->transientInfo);
			const auto fx = link_zones<FxWorld, FxWorldTransientZone>(ASSET_TYPE_FXWORLD, ASSET_TYPE_FXWORLD_TRANSIENT_ZONE, *info->transientInfo);
			ZONETOOL_INFO("Linked %zu gfx and %zu fx zones of %zu transient zones", gfx, fx, transient_zones.size());
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::jup;
			namespace target = zonetool::jup::converter::t10;

			if (!transient_zones.empty() && !linked_zones && type != source::ASSET_TYPE_IMAGE)
			{
				linked_zones = true;
				link_transient_zones(map_name);
			}

			switch (type)
			{
#define CONVERT_SAME_LAYOUT(type_, class_, struct_) \
			case source::type_: \
				target::same_layout::dump<zonetool::t10::class_, zonetool::t10::struct_>(header_as<source::struct_>(header), zonetool::t10::type_); \
				break;
			JUP_T10_SAME_LAYOUT_ASSETS(CONVERT_SAME_LAYOUT)
#undef CONVERT_SAME_LAYOUT
			case source::ASSET_TYPE_NET_CONST_STRINGS:
				target::netconststrings::dump(header_as<source::NetConstStrings>(header));
				target::xanimtree::dump_level_trees(header_as<source::NetConstStrings>(header));
				break;
			case source::ASSET_TYPE_MATERIAL:
				target::material::dump(header_as<source::Material>(header));
				break;
			case source::ASSET_TYPE_DECAL_VOLUME_MATERIAL:
				target::material::dump(header_as<source::GfxDecalVolumeMaterial>(header));
				break;
			case source::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<source::GfxImage>(header));
				break;
			case source::ASSET_TYPE_PHYSICSASSET:
				target::physics::dump(header_as<source::PhysicsAsset>(header));
				break;
			case source::ASSET_TYPE_PHYSICS_FX_SHAPE:
				target::physics::dump(header_as<source::PhysicsFXShape>(header));
				break;
			case source::ASSET_TYPE_XMODEL:
				target::xmodel::dump(header_as<source::XModel>(header));
				break;
			case source::ASSET_TYPE_MAYHEM:
				target::mayhem::dump(header_as<source::MayhemData>(header));
				break;
			case source::ASSET_TYPE_XANIMPARTS:
				target::xanim::dump(header_as<source::XAnimParts>(header));
				break;
			case source::ASSET_TYPE_XANIM_DYNAMICBONES:
				target::dynamicbones::dump(header_as<source::XAnimDynamicBones>(header));
				break;
			case source::ASSET_TYPE_NAVMESH:
				target::navmesh::dump(header_as<source::NavMeshData>(header));
				break;
			case source::ASSET_TYPE_PATHDATA:
				target::pathdata::dump(header_as<source::PathData>(header));
				break;
			case source::ASSET_TYPE_TACGRAPH:
				target::tacticalgraph::dump(header_as<source::TacticalGraphData>(header));
				break;
			case source::ASSET_TYPE_TTLOS:
				target::pathdata::dump(header_as<source::TTLOS>(header));
				break;
			case source::ASSET_TYPE_XMODEL_SURFS:
				target::xsurface::dump(header_as<source::XModelSurfs>(header));
				break;
			case source::ASSET_TYPE_CLIPMAP:
				target::clipmap::dump(header_as<source::clipMap_t>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS:
				target::mapents::dump(header_as<source::MapEnts>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS_TRZONE:
				target::mapents::dump(header_as<source::MapEntsTrZone>(header));
				break;
			case source::ASSET_TYPE_EDGE_LIST:
				target::mapents::dump(header_as<source::MapEdgeList>(header));
				break;
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(header_as<source::FxWorld>(header));
				break;
			case source::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE:
				target::fxworld::dump(header_as<source::FxWorldTransientZone>(header));
				break;
			case source::ASSET_TYPE_GLASSWORLD:
				target::fxworld::dump(header_as<source::GlassWorld>(header));
				break;
			case source::ASSET_TYPE_WATERSYSTEM:
				target::fxworld::dump(header_as<source::WaterSystem>(header));
				break;
			case source::ASSET_TYPE_WATERVIS:
				target::fxworld::dump(header_as<source::WaterVis>(header));
				break;
			case source::ASSET_TYPE_VFX:
				target::fxworld::dump(header_as<source::ParticleSystemDef>(header));
				break;
			case source::ASSET_TYPE_XCOMPOSITEMODEL:
				target::xmodel::dump(header_as<source::XCompositeModelDef>(header));
				break;
			case source::ASSET_TYPE_SCRIPTABLE:
				target::mapents::dump(header_as<source::ScriptableDef>(header));
				break;
			case source::ASSET_TYPE_SNDASSET:
				target::mapents::dump(header_as<source::SndAsset>(header));
				break;
			case source::ASSET_TYPE_SOUND_BANK:
				target::mapents::dump(header_as<source::SndBank>(header));
				break;
			case source::ASSET_TYPE_SOUND_BANK_TRANSIENT:
				target::mapents::dump(header_as<source::SndBankTransient>(header));
				break;
			case source::ASSET_TYPE_STREAMING_INFO:
				target::streaminginfo::dump(header_as<source::StreamingInfo>(header));
				break;
			case source::ASSET_TYPE_DYN_ENTITY_LIST:
				target::dynentitylist::dump(header_as<source::DynEntityList>(header));
				break;
			case source::ASSET_TYPE_KEY_VALUE_PAIRS:
				target::keyvaluepairs::dump(header_as<source::KeyValuePairs>(header));
				break;
			case source::ASSET_TYPE_COMWORLD:
				target::comworld::dump(header_as<source::ComWorld>(header));
				break;
			case source::ASSET_TYPE_IESPROFILE:
				target::comworld::dump_ies_profile(header_as<source::GfxLightIesProfile>(header));
				break;
			case source::ASSET_TYPE_GFXWORLD:
				target::gfxworld::dump(header_as<source::GfxWorld>(header));
				dumped_world = true;
				break;
			case source::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE:
				target::gfxworld::dump(header_as<source::GfxWorldTransientZone>(header));
				break;
			case source::ASSET_TYPE_GFXUMBRATOME:
				target::gfxworld::dump(header_as<source::GfxUmbraTome>(header));
				break;
			case source::ASSET_TYPE_XMODEL_DETAIL_COLLISION:
				target::physics::dump(header_as<source::XModelDetailCollision>(header));
				break;
			case source::ASSET_TYPE_VTM_SURFACEMAPSDATA:
				target::collisiontile::dump(header_as<source::VtmSurfaceMapsData>(header));
				break;
			case source::ASSET_TYPE_IMPACTTYPETOIMPACTFXTABLE:
				target::impactfx::dump(header_as<source::ImpactTypeToImpactFxTable>(header));
				break;
			case source::ASSET_TYPE_HWCONFIG:
				target::hwconfig::dump(header_as<source::HwConfig>(header));
				break;
			case source::ASSET_TYPE_VOLUMETRICCLOUD:
				target::volumetriccloud::dump(header_as<source::VolumetricCloud>(header));
				break;
			case source::ASSET_TYPE_VOLUMETRICHEIGHTMAP:
				target::volumetricheightmap::dump(header_as<source::VolumetricHeightmap>(header));
				break;
			case source::ASSET_TYPE_ST_TERRAIN:
				target::st_terrain::dump(header_as<source::StTerrain>(header));
				break;
			case source::ASSET_TYPE_SURFACE_FX:
				target::impactfx::dump(header_as<source::SurfaceFxTable>(header));
				break;
			case source::ASSET_TYPE_MAPINFO:
				break;
			default:
				skipped_types[type]++;
				break;
			}
		}

		std::vector<std::string> find_transient_zones(const std::string& zone_name)
		{
			static const std::regex suffix("_(-?[0-9]+_-?[0-9]+_[0-9]+_[0-9]+|cg_[0-9]+_[0-9]+)_tr");
			std::set<std::string> zones;
			for (const auto& path : game_files::list_zones())
			{
				const auto name = path.stem().string();
				if (name.starts_with(zone_name) && std::regex_match(name.substr(zone_name.size()), suffix))
				{
					zones.emplace(name);
				}
			}
			return {zones.begin(), zones.end()};
		}

		void dump_remaining_assets(const zonetool::jup::XAssetType type, const zonetool::t10::XAssetType target_type)
		{
			std::vector<std::pair<std::string, void*>> assets;
			db_enum_assets(type, [&](void* header)
			{
				const auto name = zonetool::jup::get_asset_name(type, header);
				const auto is_reference = (static_cast<const zonetool::jup::XHash*>(header)->value >> 63) != 0;
				const auto* target_name = zonetool::t10::type_to_string(target_type);
				if (!is_reference && !zonetool::jup::converter::t10::has_csv_row(target_name, name)
					&& !zonetool::jup::converter::t10::has_server_asset(target_name, name))
				{
					assets.emplace_back(name, header);
				}
			});

			for (const auto& [name, header] : assets)
			{
				try
				{
					dump_asset(type, header);
				}
				catch (const std::exception& e)
				{
					ZONETOOL_ERROR("Failed to dump %s \"%s\": %s", zonetool::jup::type_to_string(type), name.data(), e.what());
				}
			}

			if (!assets.empty())
			{
				ZONETOOL_INFO("Merged %zu %s assets of the required zones", assets.size(), zonetool::jup::type_to_string(type));
			}
		}

		void dump_server_assets()
		{
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_PATHDATA, zonetool::t10::ASSET_TYPE_PATHDATA);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_NAVMESH, zonetool::t10::ASSET_TYPE_NAVMESH);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_TACGRAPH, zonetool::t10::ASSET_TYPE_TACGRAPH);
		}

		void dump_transient_images()
		{
			namespace target = zonetool::jup::converter::t10;

			std::vector<zonetool::jup::GfxImage*> images;
			db_enum_assets(zonetool::jup::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, [&](void* header)
			{
				const auto* zone = header_as<zonetool::jup::GfxWorldTransientZone>(header);
				for (auto* image : {zone->image, zone->unknownF0})
				{
					if (image && !(image->name.value >> 63))
					{
						images.emplace_back(image);
					}
				}
			});

			for (auto* image : images)
			{
				if (!target::gfximage::is_dumped(image->name.value))
				{
					target::gfximage::dump(image);
				}
			}
		}

		void dump_transient_zones()
		{
			if (!dumped_world || transient_zones.empty())
			{
				return;
			}

			dump_transient_images();
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_XMODEL_SURFS, zonetool::t10::ASSET_TYPE_XMODEL_SURFS);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_EDGE_LIST, zonetool::t10::ASSET_TYPE_EDGE_LIST);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_VTM_SURFACEMAPSDATA, zonetool::t10::ASSET_TYPE_COLLISION_TILE);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_DYN_ENTITY_LIST, zonetool::t10::ASSET_TYPE_DYN_ENTITY_LIST);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE, zonetool::t10::ASSET_TYPE_FXWORLD_TRANSIENT_ZONE);
			dump_remaining_assets(zonetool::jup::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, zonetool::t10::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE);
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::jup::converter::t10::set_t10_folder(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			for (const auto& [type, count] : skipped_types)
			{
				ZONETOOL_WARNING("%zu %s assets are not converted to T10", count, zonetool::jup::type_to_string(static_cast<zonetool::jup::XAssetType>(type)));
			}

			skipped_types.clear();
			if (dumped_world)
			{
				dump_server_assets();
			}

			dump_transient_zones();
			zonetool::jup::converter::t10::infil::dump(zone_name);
			zonetool::jup::converter::t10::netconststrings::dump_level_tables();
			zonetool::jup::converter::t10::fxworld::dump_missing_jup_effects();
			zonetool::jup::converter::t10::mapents::dump_sound_banks();
			zonetool::jup::converter::t10::material::dump_region_materials();
			zonetool::jup::converter::t10::xmodel::dump_requested_models();
			zonetool::jup::converter::t10::physics::dump_missing_jup_collision();
			zonetool::jup::converter::t10::material::dump_missing_jup_materials();
			zonetool::jup::converter::t10::mapinfo::dump(zone_name, dumped_world);
			zonetool::jup::converter::t10::hwconfig::dump_missing_map_config(zone_name);
			zonetool::jup::converter::t10::material::dump_missing_jup_images();
			zonetool::jup::converter::t10::material::dump_minimap_alias(zone_name);
			zonetool::jup::converter::t10::material::dump_donor_techsets(zone_name);
			zonetool::jup::converter::t10::streaminginfo::dump_pending();
			zonetool::jup::converter::t10::infil::reset();
			zonetool::jup::converter::t10::gfximage::reset();
			zonetool::jup::converter::t10::write_server_csv(zone_name);
			zonetool::jup::converter::t10::write_loading_csv(zone_name);
			if (dumped_world)
			{
				zonetool::jup::converter::t10::write_companion_csvs(zone_name);
				dumped_world = false;
			}

			zonetool::jup::converter::t10::write_csv(zone_name);
		}

		std::vector<std::string> required_zones(const std::string& zone_name)
		{
			if (zone_name.starts_with("techsets_") || zone_name.starts_with("load_"))
			{
				return {};
			}

			std::vector<std::string> zones{"techsets_" + zone_name, "jp_" + zone_name, "ww_" + zone_name, "eng_" + zone_name, "srv_" + zone_name};
			if (game_files::find_zone("load_" + zone_name))
			{
				zones.emplace_back("load_" + zone_name);
			}

			map_name = zone_name;
			linked_zones = false;
			transient_zones = find_transient_zones(zone_name);
			zones.insert(zones.end(), transient_zones.begin(), transient_zones.end());

			return zones;
		}
	}

	const converter& definition()
	{
		static const converter jup_t10
		{
			.source = "jup",
			.target = "t10",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return jup_t10;
	}
}
