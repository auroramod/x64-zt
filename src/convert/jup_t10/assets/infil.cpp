#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "infil.hpp"
#include "material.hpp"
#include "netconststrings.hpp"

#include <t10/xpak.hpp>

#include <utils/memory.hpp>

namespace zonetool::jup::converter::t10::infil
{
	namespace
	{
		namespace target = zonetool::t10;

		using asset_key = std::pair<target::XAssetType, std::uint64_t>;

		// TODO: stock T10 infil and ending for each map without its own T10 infil zones
		const std::string stock_map = "mp_wz2_escape";
		const infil_zones stock_infil = {"mp_infil_br_wz2_escape_cer_s1_tr", "mp_infil_br_wz2_escape_ending_chopper3_tr"};

		const std::array<std::string_view, 16> stock_name_parts = {
			"br_infil_cer_s1", "br_cer_infil", "cer_exfil", "cer_s1_light", "br_infil_type_gunship", "usmc_ar_br_infil",
			"heli_heavy_infil", "heli_medium_trans", "usugar_9_sp_prop_anim", "generic_prop_x30", "helicopter_crew", "helicopter_pilot",
			"s1_cinematics_vista_cloud", "big_map_cine_clouds", "exfil_cine", "disconnect_player",
		};

		const std::array<std::string_view, 2> stock_root_names = {
			"wz_br_cer_infil_s1", "tm/gray::veh_t10_mil_us_heli_heavy_infil_interior",
		};

		std::optional<infil_zones> map_zones;
		std::vector<asset_key> stub_assets;
		std::map<std::string, target::TransientFileKey> file_keys;

		bool is_infil_file(const TransientFileReference& file)
		{
			return file.type == TRANSIENT_FILE_INFIL && file.name;
		}

		bool is_ending_file(const TransientFileReference& file)
		{
			return std::string_view(file.name).contains("_ending");
		}

		infil_zones find_map_zones(const TransientInfo& info)
		{
			infil_zones zones;
			for (const auto& file : std::span(info.transientFiles, info.transientFileCount))
			{
				if (is_infil_file(file))
				{
					(is_ending_file(file) ? zones.ending : zones.intro) = file.name;
				}
			}

			return zones;
		}

		bool needs_stock_infil(const TransientInfo& info)
		{
			const auto files = std::span(info.transientFiles, info.transientFiles ? info.transientFileCount : 0);
			return std::ranges::any_of(files, is_infil_file)
				&& std::ranges::none_of(files, [](const TransientFileReference& file) { return is_infil_file(file) && has_t10_zone(file.name); });
		}

		bool is_stock_name(const std::string_view name)
		{
			return std::ranges::any_of(stock_name_parts, [&](const std::string_view part) { return name.contains(part); });
		}

		asset_key key_of(const target::loaded_asset& asset)
		{
			return {asset.type, bare_hash(target::xhash_from_name(target::get_asset_name(asset.type, asset.header)).value)};
		}

		std::set<std::uint64_t> add_level_names(const target::loaded_zone& zone)
		{
			std::set<std::uint64_t> names;
			for (const auto name : stock_root_names)
			{
				names.emplace(target::xhash_named(name).value);
			}

			for (const auto& asset : zone.assets)
			{
				if (asset.referenced || asset.type != target::ASSET_TYPE_NET_CONST_STRINGS)
				{
					continue;
				}

				const auto* table = static_cast<const target::NetConstStrings*>(asset.header);
				if (table->sourceType != target::NETCONSTSTRINGSOURCE_MAP || table->listType || !table->stringList)
				{
					continue;
				}

				for (const auto* name : std::span(table->stringList, table->entryCount))
				{
					if (name && is_stock_name(name))
					{
						netconststrings::add_level_name(table->stringType, name);
						names.emplace(target::xhash_named(name).value);
					}
				}
			}

			return names;
		}

		void read_file_keys(const target::loaded_zone& zone)
		{
			for (const auto& asset : zone.assets)
			{
				const auto* info = !asset.referenced && asset.type == target::ASSET_TYPE_STREAMING_INFO
					? static_cast<const target::StreamingInfo*>(asset.header)->transientInfo : nullptr;
				for (auto i = 0u; info && info->transientFiles && i < info->transientFileCount; i++)
				{
					const auto& file = info->transientFiles[i];
					if (file.name && (file.name == stock_infil.intro || file.name == stock_infil.ending))
					{
						std::memcpy(&file_keys[file.name], file.unknown8, sizeof(target::TransientFileKey));
					}
				}
			}
		}

		void dump_infil_zone(const std::string& stock_name, const std::string& name)
		{
			if (name.empty())
			{
				return;
			}

			const auto zone = load_t10_zone(stock_name);
			db_scope scope(*zone.db);

			auto rows = std::format("rename,{},{}\n", target::xhash_name(target::xhash(stock_name)), name);
			for (const auto& asset : zone.zone->assets)
			{
				if (asset.referenced)
				{
					continue;
				}

				target::dump_loaded_asset(asset);
				rows += std::format("{},{}\n", target::type_to_string(asset.type), target::get_asset_name(asset.type, asset.header));

				auto key = key_of(asset);
				if (key.first == target::ASSET_TYPE_STREAMING_INFO)
				{
					key.second = target::xhash(name).value;
				}

				stub_assets.emplace_back(key);
			}

			write_text(name + ".csv", rows);
		}

		void dump_stock_asset(const target::loaded_asset& asset, const std::string& name)
		{
			if (asset.type == target::ASSET_TYPE_IMAGE)
			{
				auto image = *static_cast<const target::GfxImage*>(asset.header);
				if ((image.flags & target::IMG_FLAG_STREAMED) && image.streams)
				{
					gfximage::trim_to_present_streams(image, name, target::xpak::read);
				}

				target::gfx_image::dump(&image);
				gfximage::add_streamed_image(image);
				return;
			}

			target::dump_loaded_asset(asset);
		}

		void dump_stock_assets()
		{
			const auto zone = load_t10_zone(stock_map);
			auto previous_files = game_files::exchange(target::definition().open_files(t10_folder()));
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });
			db_scope scope(*zone.db);

			read_file_keys(*zone.zone);
			const auto names = add_level_names(*zone.zone);

			std::map<asset_key, const target::loaded_asset*> assets;
			std::vector<asset_key> pending;
			for (const auto& asset : zone.zone->assets)
			{
				if (asset.referenced)
				{
					continue;
				}

				const auto key = key_of(asset);
				assets.try_emplace(key, &asset);
				if (names.contains(key.second))
				{
					pending.emplace_back(key);
				}
			}

			std::set<asset_key> visited;
			std::map<target::XAssetType, std::size_t> counts;
			while (!pending.empty())
			{
				const auto key = pending.back();
				pending.pop_back();
				if (!visited.emplace(key).second)
				{
					continue;
				}

				if (key.first == target::ASSET_TYPE_TECHNIQUE_SET)
				{
					material::request_stock_techset(stock_map, key.second);
					continue;
				}

				const auto asset = assets.find(key);
				if (asset == assets.end())
				{
					continue;
				}

				const auto* type = target::type_to_string(key.first);
				const auto name = target::get_asset_name(key.first, asset->second->header);
				if (has_csv_row(type, name))
				{
					continue;
				}

				dump_stock_asset(*asset->second, name);
				add_csv_row(type, name);
				counts[key.first]++;

				if (const auto references = zone.zone->references.find(asset->second->header); references != zone.zone->references.end())
				{
					for (const auto& reference : references->second)
					{
						pending.emplace_back(reference.type, reference.name);
					}
				}
			}

			for (const auto& [type, count] : counts)
			{
				ZONETOOL_INFO("stock infil: %zu %s assets", count, target::type_to_string(type));
			}
		}
	}

	void dump(const std::string& map_name)
	{
		reset();
		const auto* streaming = static_cast<const StreamingInfo*>(db_find_asset(ASSET_TYPE_STREAMING_INFO, xhash_name(xhash(map_name))));
		if (!streaming || !streaming->transientInfo || !needs_stock_infil(*streaming->transientInfo))
		{
			return;
		}

		if (!has_t10_zone(stock_map) || !has_t10_zone(stock_infil.intro) || !has_t10_zone(stock_infil.ending))
		{
			ZONETOOL_WARNING("the T10 infil of %s is missing, %s has no infil", stock_map.data(), map_name.data());
			return;
		}

		ZONETOOL_INFO("%s uses the infil of %s", map_name.data(), stock_map.data());
		dump_stock_assets();
		map_zones = find_map_zones(*streaming->transientInfo);
		dump_infil_zone(stock_infil.intro, map_zones->intro);
		dump_infil_zone(stock_infil.ending, map_zones->ending);
	}

	void reset()
	{
		map_zones.reset();
		stub_assets.clear();
		file_keys.clear();
	}

	const std::optional<infil_zones>& zones()
	{
		return map_zones;
	}

	void convert_transient_info(const TransientInfo& source, target::TransientInfo& result, utils::memory::allocator& allocator)
	{
		if (!map_zones)
		{
			return;
		}

		for (auto i = 0u; i < source.transientFileCount; i++)
		{
			if (!is_infil_file(source.transientFiles[i]))
			{
				continue;
			}

			auto key = file_keys.at(is_ending_file(source.transientFiles[i]) ? stock_infil.ending : stock_infil.intro);
			key.nameHash = source.transientFiles[i].nameHash.value;
			std::memcpy(result.transientFiles[i].unknown8, &key, sizeof(key));
		}

		result.transientAssetCount = static_cast<unsigned int>(stub_assets.size());
		result.transientAssets = allocator.allocate_array<target::TransientAssetReference>(stub_assets.size());
		for (auto i = 0u; i < stub_assets.size(); i++)
		{
			result.transientAssets[i].nameHash.value = stub_assets[i].second;
			result.transientAssets[i].type = stub_assets[i].first;
			result.transientAssets[i].fileIndex = 0xFFFF;
			result.transientAssets[i].isStub = true;
		}
	}
}
