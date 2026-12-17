#include <std_include.hpp>
#include "../include.hpp"
#include "common_refs.hpp"
#include "gfximage.hpp"
#include "material.hpp"
#include "animtree.hpp"

#include <iw8/zone/loader.hpp>
#include <io/game_files.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace zonetool::iw8::converter::backport::common_refs
{
	namespace
	{
		constexpr std::array pullable_types
		{
			ASSET_TYPE_IMAGE,
			ASSET_TYPE_MATERIAL,
			ASSET_TYPE_XMODEL_SURFS,
			ASSET_TYPE_XMODEL,
		};

		constexpr std::array resident_120_zones
		{
			"code_pre_gfx",
			"code_post_gfx",
			"common",
			"common_base_mp",
			"common_mp",
			"common_core_mp",
			"common_stream_mp",
			"global",
			"global_mp",
			"global_core_mp",
			"global_stream_mp",
			"techsets_common",
			"techsets_common_base_mp",
			"techsets_common_mp",
			"techsets_common_core_mp",
			"techsets_common_stream_mp",
			"techsets_global",
			"techsets_global_mp",
			"techsets_global_core_mp",
			"techsets_global_stream_mp",
			"ww_common",
			"ww_common_base_mp",
			"ww_common_mp",
			"ww_common_core_mp",
			"ww_common_stream_mp",
			"ww_global",
			"ww_global_mp",
			"ww_global_core_mp",
			"ww_global_stream_mp",
		};

		constexpr std::array source_164_asset_zones
		{
			"common_br_mp",
			"global_stream_mp",
			"common",
			"global_mp",
			"common_mp",
			"global_core_mp",
			"common_core_mp",
			"common_base_mp",
			"global",
			"code_post_gfx",
			"code_pre_gfx",
		};

		constexpr std::array source_164_material_zones
		{
			"techsets_common_br_mp",
			"techsets_common",
			"techsets_common_mp",
			"techsets_global_stream_mp",
			"techsets_global_core_mp",
			"techsets_common_core_mp",
			"techsets_global_mp",
			"techsets_global",
			"techsets_common_base_mp",
			"techsets_common_stream_mp",
			"ww_common_br_mp",
		};

		std::optional<std::unordered_set<std::string>> resident_assets_120;
		std::vector<std::string> map_transient_zones;

		bool is_pullable_type(const XAssetType type)
		{
			return std::ranges::find(pullable_types, type) != pullable_types.end();
		}

		std::optional<XAssetType> parse_pullable_type(const std::string_view type_name)
		{
			for (const auto type : pullable_types)
			{
				if (type_to_string(type) == type_name)
				{
					return type;
				}
			}
			return {};
		}

		std::string asset_key(const XAssetType type, const std::string_view name)
		{
			return std::format("{},{}", type_to_string(type), name);
		}

		bool is_map_zone(const std::string& zone_name)
		{
			return !zone_name.starts_with("techsets_")
				&& !zone_name.starts_with("ww_")
				&& !zone_name.starts_with("eng_")
				&& !zone_name.starts_with("patch_")
				&& !zone_name.ends_with("_tr")
				&& !zone_name.starts_with("common")
				&& !zone_name.starts_with("global")
				&& !zone_name.starts_with("code_");
		}

		std::string resident_signature(const std::vector<std::string>& zones)
		{
			auto result = std::format("iw8 1.20 resident 2\nfolder {}\n", target_folder().string());
			for (const auto& zone : zones)
			{
				result += std::format("zone {}\n", zone);
			}
			return result;
		}

		std::optional<std::unordered_set<std::string>> read_resident_cache(const std::string& signature)
		{
			std::string data;
			if (!utils::io::read_file(filesystem::get_cache_path("resident_120.txt"), &data) || !data.starts_with(signature))
			{
				return {};
			}

			std::unordered_set<std::string> result;
			std::istringstream stream(data.substr(signature.size()));
			std::string line;
			while (std::getline(stream, line))
			{
				if (!line.empty())
				{
					result.emplace(std::move(line));
				}
			}
			return result;
		}

		void write_resident_cache(const std::string& signature, const std::unordered_set<std::string>& entries)
		{
			auto data = signature;
			for (const auto& key : entries)
			{
				data += key;
				data += '\n';
			}
			utils::io::write_file(filesystem::get_cache_path("resident_120.txt"), data);
		}

		const std::unordered_set<std::string>& get_resident_120()
		{
			if (resident_assets_120)
			{
				return *resident_assets_120;
			}

			auto previous_files = game_files::exchange(open_target_files());
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

			std::vector<std::string> existing_zones;
			for (const auto* zone_name : resident_120_zones)
			{
				if (game_files::find_zone(zone_name))
				{
					existing_zones.emplace_back(zone_name);
				}
			}

			const auto signature = resident_signature(existing_zones);
			resident_assets_120 = read_resident_cache(signature);
			if (resident_assets_120)
			{
				return *resident_assets_120;
			}

			ZONETOOL_INFO("Scanning IW8 1.20 resident common zones...");
			std::unordered_set<std::string> entries;
			for (const auto& zone_name : existing_zones)
			{
				try
				{
					const auto path = game_files::find_zone(zone_name);
					if (!path)
					{
						continue;
					}

					const auto database = db_create();
					db_scope scope(*database);
					const auto zone = load_zone(*path);
					for (const auto& asset : zone->assets)
					{
						if (!asset.referenced && is_pullable_type(asset.type))
						{
							if (asset.type == ASSET_TYPE_XMODEL_SURFS)
							{
								const auto* surfs = static_cast<const XModelSurfs*>(asset.header);
								if (surfs->shared && (surfs->shared->flags & XSURFACE_SHARED_STREAMED))
								{
									continue;
								}
							}
							entries.emplace(asset_key(asset.type, get_asset_name(asset.type, asset.header)));
						}
					}
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("Skipped IW8 1.20 resident zone \"%s\": %s", zone_name.data(), e.what());
				}
			}

			write_resident_cache(signature, entries);
			resident_assets_120 = std::move(entries);
			return *resident_assets_120;
		}

		void collect_csv_refs(const std::string& path, const bool all_pullable,
			std::unordered_set<std::string>& owned, std::unordered_set<std::string>& needed,
			const std::unordered_set<std::string>& resident)
		{
			std::string data;
			if (!utils::io::read_file(path, &data))
			{
				return;
			}

			for (auto row : utils::string::split(data, '\n'))
			{
				if (!row.empty() && row.back() == '\r')
				{
					row.pop_back();
				}

				const auto comma = row.find(',');
				if (comma == std::string::npos)
				{
					continue;
				}

				const std::string_view type_str(row.data(), comma);
				const auto type = parse_pullable_type(type_str);
				if (!type)
				{
					continue;
				}

				const std::string_view rest(row.data() + comma + 1, row.size() - comma - 1);
				if (rest.starts_with(','))
				{
					if (!all_pullable && *type != ASSET_TYPE_IMAGE)
					{
						continue;
					}
					const auto name = rest.substr(1);
					const auto key = asset_key(*type, name);
					if (!owned.contains(key) && !resident.contains(key))
					{
						needed.insert(key);
					}
				}
				else if (all_pullable || *type == ASSET_TYPE_MATERIAL)
				{
					owned.insert(asset_key(*type, rest));
				}
			}
		}

		void dump_pulled_asset(const XAssetType type, void* header)
		{
			switch (type)
			{
			case ASSET_TYPE_IMAGE:
				gfximage::dump(static_cast<GfxImage*>(header));
				break;
			case ASSET_TYPE_MATERIAL:
				material::dump(static_cast<Material*>(header));
				break;
			case ASSET_TYPE_SCRIPTABLE:
				animtree::dump_scriptable(static_cast<ScriptableDef*>(header));
				break;
			default:
				zonetool::iw8::dump_asset(type, header);
				break;
			}
		}

		void add_dependency(const XAssetType type, const char* name,
			const std::unordered_set<std::string>& owned, const std::unordered_set<std::string>& resident,
			const std::unordered_set<std::string>& pulled, std::unordered_set<std::string>& needed)
		{
			if (!name || !name[0])
			{
				return;
			}

			const auto key = asset_key(type, name);
			if (owned.contains(key) || pulled.contains(key))
			{
				return;
			}

			if (resident.contains(key))
			{
				add_csv_row(type_to_string(type), ","s + name);
				return;
			}

			needed.insert(key);
		}

		void collect_dependencies(const XAssetType type, void* header,
			const std::unordered_set<std::string>& owned, const std::unordered_set<std::string>& resident,
			const std::unordered_set<std::string>& pulled, std::unordered_set<std::string>& needed)
		{
			if (type == ASSET_TYPE_MATERIAL)
			{
				const auto* mat = static_cast<const Material*>(header);
				for (auto i = 0; mat->textureTable && i < mat->textureCount; ++i)
				{
					if (const auto* img = mat->textureTable[i].image)
					{
						add_dependency(ASSET_TYPE_IMAGE, img->name, owned, resident, pulled, needed);
					}
				}
			}
			else if (type == ASSET_TYPE_XMODEL)
			{
				const auto* model = static_cast<const XModel*>(header);
				for (auto i = 0; model->materialHandles && i < model->numsurfs; ++i)
				{
					if (const auto* mat = model->materialHandles[i])
					{
						add_dependency(ASSET_TYPE_MATERIAL, mat->name, owned, resident, pulled, needed);
					}
				}
				for (const auto& lod : model->lodInfo)
				{
					if (lod.modelSurfsStaging)
					{
						add_dependency(ASSET_TYPE_XMODEL_SURFS, lod.modelSurfsStaging->name, owned, resident, pulled, needed);
					}
				}
				for (auto i = 0; model->mdaoVolumes && i < model->mdaoVolumeCount; ++i)
				{
					if (const auto* img = model->mdaoVolumes[i].volumeData)
					{
						add_dependency(ASSET_TYPE_IMAGE, img->name, owned, resident, pulled, needed);
					}
				}
			}
		}

		void scan_164_zones(const std::span<const char* const> zones,
			const std::unordered_set<std::string>& owned, const std::unordered_set<std::string>& resident,
			std::unordered_set<std::string>& needed, std::unordered_set<std::string>& pulled,
			std::map<std::string, std::size_t>& pulled_counts)
		{
			for (const auto* zone_name : zones)
			{
				if (needed.empty())
				{
					break;
				}

				const auto path = game_files::find_zone(zone_name);
				if (!path)
				{
					continue;
				}

				try
				{
					const auto database = db_create();
					db_scope scope(*database);
					const auto zone = load_zone(*path);
					for (const auto& asset : zone->assets)
					{
						if (asset.referenced || !is_pullable_type(asset.type))
						{
							continue;
						}

						const auto* name = get_asset_name(asset.type, asset.header);
						if (!name || !name[0])
						{
							continue;
						}

						const auto key = asset_key(asset.type, name);
						if (!needed.erase(key) || !pulled.insert(key).second)
						{
							continue;
						}

						collect_dependencies(asset.type, asset.header, owned, resident, pulled, needed);
						dump_pulled_asset(asset.type, asset.header);
						const auto* type_str = type_to_string(asset.type);
						add_csv_row(type_str, name);
						++pulled_counts[type_str];
					}
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("Skipped 1.67 common zone \"%s\": %s", zone_name, e.what());
				}
			}
		}
	}

	void note_streaming_info(const StreamingInfo* info)
	{
		if (!info || !info->transientInfo)
		{
			return;
		}

		for (auto i = 0u; info->transientInfo->transientFiles && i < info->transientInfo->transientFileCount; ++i)
		{
			const auto* name = info->transientInfo->transientFiles[i].name;
			if (!name || !name[0])
			{
				continue;
			}

			const std::string_view sv(name);
			if (sv.ends_with("_tr") && sv.find("_cg_") == std::string_view::npos)
			{
				if (std::ranges::find(map_transient_zones, sv) == map_transient_zones.end())
				{
					map_transient_zones.emplace_back(sv);
				}
			}
		}
	}

	void dump_missing(const std::string& zone_name)
	{
		const auto transients = std::exchange(map_transient_zones, {});
		if (!is_map_zone(zone_name))
		{
			return;
		}

		const auto& resident = get_resident_120();
		const auto dump_path = filesystem::get_dump_path();

		std::unordered_set<std::string> owned;
		std::unordered_set<std::string> needed;
		collect_csv_refs(dump_path + zone_name + ".iw8.csv", true, owned, needed, resident);
		collect_csv_refs(dump_path + "../techsets_" + zone_name + "/techsets_" + zone_name + ".csv", false, owned, needed, resident);
		collect_csv_refs(dump_path + "../ww_" + zone_name + "/ww_" + zone_name + ".csv", false, owned, needed, resident);

		if (needed.empty())
		{
			return;
		}

		std::vector<const char*> transient_ptrs;
		const auto prefix = zone_name + "_";
		for (const auto& name : transients)
		{
			if (name.starts_with(prefix))
			{
				transient_ptrs.push_back(name.c_str());
			}
		}

		std::unordered_set<std::string> pulled;
		std::map<std::string, std::size_t> pulled_counts;

		for (auto pass = 0; pass < 3 && !needed.empty(); ++pass)
		{
			const auto before = pulled.size();
			scan_164_zones(source_164_material_zones, owned, resident, needed, pulled, pulled_counts);
			if (!needed.empty())
			{
				scan_164_zones(source_164_asset_zones, owned, resident, needed, pulled, pulled_counts);
			}
			if (!needed.empty() && !transient_ptrs.empty())
			{
				scan_164_zones(transient_ptrs, owned, resident, needed, pulled, pulled_counts);
			}
			if (pulled.size() == before)
			{
				break;
			}
		}

		if (!pulled_counts.empty())
		{
			std::string summary;
			for (const auto& [type_str, count] : pulled_counts)
			{
				summary += (summary.empty() ? "" : ", ") + std::format("{}={}", type_str, count);
			}
			ZONETOOL_INFO("Pulled missing 1.67 common assets for \"%s\": %s (remaining unresolved=%zu)",
				zone_name.data(), summary.data(), needed.size());
		}
	}
}
