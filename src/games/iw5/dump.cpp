#include <std_include.hpp>
#include "iw5.hpp"
#include "zone/loader.hpp"

#include <game.hpp>
#include <io/game_files.hpp>
#include <io/output_cache.hpp>
#include <formats/archives/iwd.hpp>
#include <zone/script_assets.hpp>

namespace zonetool::iw5
{
	namespace
	{
		std::unordered_set<const void*> required_headers;
		std::unordered_set<const void*> dumped_headers;

		constexpr const char* asset_type_names[]
		{
			"physpreset",
			"phys_collmap",
			"xanim",
			"xmodelsurfs",
			"xmodel",
			"material",
			"pixelshader",
			"vertexshader",
			"vertexdecl",
			"techset",
			"image",
			"sound",
			"sndcurve",
			"loaded_sound",
			"col_map_mp",
			"com_map",
			"glass_map",
			"aipaths",
			"vehicle_track",
			"map_ents",
			"fx_map",
			"gfx_map",
			"lightdef",
			"ui_map",
			"font",
			"menufile",
			"menu",
			"localize",
			"attachment",
			"weapon",
			"snddriverglobals",
			"fx",
			"impactfx",
			"surfacefx",
			"aitype",
			"mptype",
			"character",
			"xmodelalias",
			"rawfile",
			"scriptfile",
			"stringtable",
			"leaderboard",
			"structureddatadef",
			"tracer",
			"vehicle",
			"addon_map_ents",
		};

		static_assert(std::size(asset_type_names) == ASSET_TYPE_COUNT);

		std::string asset_csv(const std::vector<loaded_asset>& assets)
		{
			std::string text;
			for (const auto& asset : assets)
			{
				text += std::format("{},{}{}\n", type_to_string(asset.type),
					asset.referenced ? "," : "", get_asset_name(asset.type, asset.header));
			}

			return text;
		}

		template <typename Asset, typename S>
		void dump_if_supported(S* header)
		{
			if constexpr (requires { Asset::dump(header); })
			{
				Asset::dump(header);
			}
		}

		void dump_native(const loaded_asset& asset)
		{
			switch (asset.type)
			{
#define DUMP_ASSET(type, asset_class, struct_name) 			case type: 				dump_if_supported<asset_class>(static_cast<struct_name*>(asset.header)); 				break;
				IW5_READ_ONLY_ASSETS(DUMP_ASSET)
#undef DUMP_ASSET
			default:
				break;
			}
		}

		void dump_loaded(const loaded_asset& asset, const converter* converter)
		{
			if (converter)
			{
				converter->dump_asset(asset.type, asset.header);
			}
			else
			{
				dump_native(asset);
			}
		}

		void write_asset_csv(const loaded_zone& zone)
		{
			filesystem::file csv(zone.name + ".csv");
			csv.open("wb");
			csv.write(asset_csv(zone.assets));
			csv.close();
		}

		void prepare_paths(const std::filesystem::path& zone_folder, const std::string& fastfile)
		{
			filesystem::set_zone_folder(zone_folder);
			auto game_root = zone_folder;
			while (game_root.has_parent_path() && game_root != game_root.parent_path() && !std::filesystem::exists(game_root / "main"))
			{
				game_root = game_root.parent_path();
			}
			iwd::set_root(game_root);
			filesystem::set_fastfile(fastfile);
			filesystem::set_language("english", "eng");
		}

		std::vector<std::unique_ptr<loaded_zone>> load_required_zones(const converter* converter, const std::filesystem::path& zone_path)
		{
			std::vector<std::unique_ptr<loaded_zone>> zones;
			if (!converter || !converter->required_zones)
			{
				return zones;
			}

			const auto zone_name = zone_path.stem().string();
			for (const auto& name : converter->required_zones(zone_name))
			{
				if (name == zone_name)
				{
					continue;
				}

				const auto path = game_files::find_zone(name);
				if (!path)
				{
					ZONETOOL_WARNING("Required zone \"%s\" not found", name.data());
					continue;
				}

				ZONETOOL_INFO("Loading required zone \"%s\"...", name.data());
				zones.emplace_back(load_zone(*path));
			}

			return zones;
		}

		void dump_required_asset(const XAssetType type, void* header, const converter* converter);

		void dump_required_effect(const FxEffectDefRef& reference, const converter* converter)
		{
			if (reference.name)
			{
				dump_required_asset(ASSET_TYPE_FX, db_find_asset(ASSET_TYPE_FX, reference.name.get()), converter);
			}
		}

		void dump_required_visuals(const FxElemDef& elem, const FxElemVisuals& visuals, const converter* converter)
		{
			switch (elem.elemType)
			{
			case FX_ELEM_TYPE_SOUND:
				if (visuals.soundName)
				{
					dump_required_asset(ASSET_TYPE_SOUND, db_find_asset(ASSET_TYPE_SOUND, visuals.soundName.get()), converter);
				}
				break;
			case FX_ELEM_TYPE_RUNNER:
				dump_required_effect(visuals.effectDef, converter);
				break;
			case FX_ELEM_TYPE_MODEL:
				dump_required_asset(ASSET_TYPE_XMODEL, visuals.model.get(), converter);
				break;
			case FX_ELEM_TYPE_OMNI_LIGHT:
			case FX_ELEM_TYPE_SPOT_LIGHT:
				dump_required_asset(ASSET_TYPE_LIGHT_DEF, visuals.lightDef.get(), converter);
				break;
			default:
				dump_required_asset(ASSET_TYPE_MATERIAL, visuals.material.get(), converter);
				break;
			}
		}

		void dump_dependencies(const XAssetType type, void* header, const converter* converter)
		{
			if (type == ASSET_TYPE_MATERIAL)
			{
				const auto material = static_cast<Material*>(header);
				const auto textures = material->textureTable.get();
				for (auto i = 0; textures && i < material->textureCount; i++)
				{
					if (textures[i].semantic != TS_WATER_MAP)
					{
						dump_required_asset(ASSET_TYPE_IMAGE, textures[i].u.image.get(), converter);
					}
				}
			}
			else if (type == ASSET_TYPE_XMODEL)
			{
				const auto model = static_cast<XModel*>(header);
				dump_required_asset(ASSET_TYPE_PHYSPRESET, model->physPreset.get(), converter);
				dump_required_asset(ASSET_TYPE_PHYSCOLLMAP, model->physCollmap.get(), converter);
				for (auto i = 0; i < model->numLods; i++)
				{
					dump_required_asset(ASSET_TYPE_XMODEL_SURFS, model->lodInfo[i].modelSurfs.get(), converter);
				}

				const auto materials = model->materialHandles.get();
				for (auto i = 0; materials && i < model->numsurfs; i++)
				{
					dump_required_asset(ASSET_TYPE_MATERIAL, materials[i].get(), converter);
				}
			}
			else if (type == ASSET_TYPE_SOUND)
			{
				const auto sound = static_cast<snd_alias_list_t*>(header);
				for (auto i = 0; i < sound->count; i++)
				{
					const auto& alias = sound->head.get()[i];
					if (alias.secondaryAliasName)
					{
						const auto secondary = db_find_asset(ASSET_TYPE_SOUND, alias.secondaryAliasName.get());
						dump_required_asset(ASSET_TYPE_SOUND, secondary, converter);
					}

					const auto file = alias.soundFile.get();
					if (file && file->type == SAT_LOADED)
					{
						dump_required_asset(ASSET_TYPE_LOADED_SOUND, file->u.loadSnd.get(), converter);
					}
				}
			}
			else if (type == ASSET_TYPE_FX)
			{
				const auto effect = static_cast<FxEffectDef*>(header);
				const auto count = effect->elemDefCountLooping + effect->elemDefCountOneShot + effect->elemDefCountEmission;
				for (auto i = 0; i < count; i++)
				{
					const auto& elem = effect->elemDefs.get()[i];
					dump_required_effect(elem.effectOnImpact, converter);
					dump_required_effect(elem.effectOnDeath, converter);
					dump_required_effect(elem.effectEmitted, converter);

					if (elem.elemType == FX_ELEM_TYPE_DECAL)
					{
						for (auto j = 0; j < elem.visualCount; j++)
						{
							for (const auto& material : elem.visuals.markArray.get()[j].materials)
							{
								dump_required_asset(ASSET_TYPE_MATERIAL, material.get(), converter);
							}
						}
						continue;
					}

					if (elem.visualCount == 1)
					{
						dump_required_visuals(elem, elem.visuals.instance, converter);
						continue;
					}

					for (auto j = 0; j < elem.visualCount; j++)
					{
						dump_required_visuals(elem, elem.visuals.array.get()[j], converter);
					}
				}
			}
		}

		void dump_required_asset(const XAssetType type, void* header, const converter* converter)
		{
			if (!header || !required_headers.contains(header) || !dumped_headers.insert(header).second)
			{
				return;
			}

			try
			{
				converter->dump_asset(type, header);
			}
			catch (const std::exception& e)
			{
				ZONETOOL_ERROR("Failed to dump %s \"%s\": %s", type_to_string(type), get_asset_name(type, header), e.what());
			}

			dump_dependencies(type, header, converter);
		}

		void* find_asset_by_suffix(const XAssetType type, const std::string& text)
		{
			for (std::size_t offset = 0; offset < text.size(); offset++)
			{
				if (const auto header = db_find_asset(type, text.substr(offset)))
				{
					return header;
				}
			}
			return nullptr;
		}

		void dump_script_dependencies(const ScriptFile* script, const converter* converter)
		{
			for (const auto& text : scriptfile::strings(script)) // operand bytes can precede a string
			{
				for (const auto type : {ASSET_TYPE_FX, ASSET_TYPE_SOUND})
				{
					dump_required_asset(type, find_asset_by_suffix(type, text), converter);
				}
			}
		}

		void dump_required_references(const loaded_zone& zone, const std::vector<std::unique_ptr<loaded_zone>>& required_zones,
			const converter* converter)
		{
			for (const auto& required_zone : required_zones)
			{
				for (const auto& asset : required_zone->assets)
				{
					if (!asset.referenced)
					{
						required_headers.insert(asset.header);
					}
				}
			}

			for (const auto& asset : zone.assets)
			{
				if (asset.referenced && (asset.type == ASSET_TYPE_MATERIAL || asset.type == ASSET_TYPE_XMODEL || asset.type == ASSET_TYPE_IMAGE))
				{
					dump_required_asset(asset.type, asset.header, converter);
				}
				else if (!asset.referenced && (asset.type == ASSET_TYPE_FX || asset.type == ASSET_TYPE_XMODEL || asset.type == ASSET_TYPE_SOUND))
				{
					dump_dependencies(asset.type, asset.header, converter);
				}
				else if (!asset.referenced && asset.type == ASSET_TYPE_SCRIPTFILE)
				{
					dump_script_dependencies(static_cast<ScriptFile*>(asset.header), converter);
				}
			}

			for (const auto& script : {"maps/mp/" + zone.name, "maps/mp/" + zone.name + "_fx", "maps/createfx/" + zone.name + "_fx"})
			{
				const auto file = static_cast<RawFile*>(db_find_asset(ASSET_TYPE_RAWFILE, script + ".gsc"));
				if (!file || !file->buffer)
				{
					continue;
				}

				const auto text = rawfile::text(file);
				for (const auto& effect : get_script_effects(text))
				{
					dump_required_asset(ASSET_TYPE_FX, db_find_asset(ASSET_TYPE_FX, effect), converter);
				}
				for (const auto& sound : get_script_sounds(text))
				{
					dump_required_asset(ASSET_TYPE_SOUND, db_find_asset(ASSET_TYPE_SOUND, sound), converter);
				}
			}
		}

		void clear_loaded_data()
		{
			required_headers.clear();
			dumped_headers.clear();
			db_clear();
			x86::address_space::reset();
		}
	}

	const char* type_to_string(const XAssetType type)
	{
		return asset_type_names[type];
	}

	std::int32_t type_to_int(const std::string& type)
	{
		for (std::int32_t i = 0; i < ASSET_TYPE_COUNT; i++)
		{
			if (asset_type_names[i] == type)
			{
				return i;
			}
		}

		return -1;
	}

	void dump_required_asset(const XAssetType type, const std::string& name, const converter* converter)
	{
		const auto header = db_find_asset(type, name);
		if (!header)
		{
			ZONETOOL_WARNING("%s \"%s\" of a script is not loaded", type_to_string(type), name.data());
			return;
		}

		dump_required_asset(type, header, converter);
	}

	void dump_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const converter* converter)
	{
		const auto _ = gsl::finally(clear_loaded_data);

		prepare_paths(zone_folder, zone_path.stem().string());
		const dump_cache_scope cache(filesystem::get_dump_path());
		const auto required_zones = load_required_zones(converter, zone_path);
		ZONETOOL_INFO("Loading zone \"%s\"...", zone_path.stem().string().data());
		const auto zone = load_zone(zone_path);

		ZONETOOL_INFO("Dumping %zu assets...", zone->assets.size());
		for (const auto& asset : zone->assets)
		{
			if (asset.referenced)
			{
				continue;
			}

			try
			{
				dump_loaded(asset, converter);
			}
			catch (const std::exception& e)
			{
				ZONETOOL_ERROR("Failed to dump %s \"%s\": %s", type_to_string(asset.type),
					get_asset_name(asset.type, asset.header), e.what());
			}
		}

		dump_required_references(*zone, required_zones, converter);
		write_asset_csv(*zone);
		if (converter && converter->finish)
		{
			converter->finish(zone->name);
		}
		ZONETOOL_INFO("Zone \"%s\" dumped to %s", zone->name.data(), filesystem::get_dump_path().data());
	}

	void dump_asset(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path, const std::string& type_name,
		const std::string& name, const converter* converter)
	{
		const auto type = type_to_int(type_name);
		if (type < 0)
		{
			throw std::runtime_error(std::format("unknown asset type \"{}\"", type_name));
		}

		const auto _ = gsl::finally(clear_loaded_data);

		prepare_paths(zone_folder, zone_path.stem().string());
		const dump_cache_scope cache(filesystem::get_dump_path());
		const auto zone = load_zone(zone_path);

		filesystem::set_dump_folder("assets");
		auto found = false;
		for (const auto& asset : zone->assets)
		{
			if (asset.type == type && !asset.referenced && (name == "*" || name == get_asset_name(asset.type, asset.header)))
			{
				dump_loaded(asset, converter);
				found = true;
			}
		}

		if (converter && converter->finish)
		{
			converter->finish(zone->name);
		}

		if (!found)
		{
			throw std::runtime_error(std::format("{} \"{}\" is not in zone \"{}\"", type_name, name, zone->name));
		}

		ZONETOOL_INFO("%s \"%s\" dumped to %s", type_name.data(), name.data(), filesystem::get_dump_path().data());
	}

	void verify_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path)
	{
		const auto _ = gsl::finally(clear_loaded_data);

		prepare_paths(zone_folder, zone_path.stem().string());
		load_zone(zone_path);
	}

	std::string list_zone(const std::filesystem::path& zone_folder, const std::filesystem::path& zone_path)
	{
		const auto _ = gsl::finally(clear_loaded_data);

		prepare_paths(zone_folder, zone_path.stem().string());
		return asset_csv(load_zone(zone_path)->assets);
	}
}
