#include <std_include.hpp>
#include "mapinfo.hpp"
#include "misc.hpp"

#include <io/game_files.hpp>
#include <utils/string.hpp>

namespace zonetool::t10::converter::sat::mapinfo
{
	namespace
	{
		constexpr std::uint64_t removed_keys[] = {0xC87853C0A63BFC1C, 0xCAA6C770CCA08D8E};

		constexpr map_info_field stock_fields[] = {
			{0x03492908A9B4D408, 0x7B717FCD78BE82E7, 15, 0x0, nullptr},
			{0x05650707D453D15D, 0x9BBD17460D9384EA, 15, 0x0, nullptr},
			{0x133F64784A05A52A, 0xF17D0C0ABDD37D65, 5, 0x0, ""},
			{0x3C18DBAAA23FD02F, 0xA28975A472209F6E, 8, 0x0, nullptr},
			{0x3C4687018466F2B6, 0x9A21B709E5648CDF, 1, 0x0, nullptr},
			{0x463F197B21CDAC14, 0x94C4792728A74C77, 5, 0x0, ""},
			{0x48A78C4ACD610293, 0x6C6870743FFCF686, 5, 0x0, ""},
			{0x5D192A768B09799F, 0x41B7A8658EFB0168, 15, 0x0, nullptr},
			{0x6BC6130D52580AB2, 0x497369D7D5E65487, 5, 0x0, ""},
			{0x6D58B867E8949AA3, 0xAE6DF51A3F4A53FE, 1, 0x0, nullptr},
			{0x71733A706F9EFAD4, 0x7C2D9992F8E1784F, 5, 0x0, "_expanded"},
			{0x73E49611B6003AB6, 0x7A22933C748B3789, 15, 0x5336F9DE7BC81D04, nullptr},
			{0x767DFA779CD6FB50, 0x3B1EED4C0F9184C5, 3, 0x0, nullptr},
			{0x78FA580A774B0672, 0x88825DCC590B58A1, 5, 0x0, ""},
			{0x7BD899BFBECFD121, 0x35594E413F590FDE, 15, 0x1C854E79C164E834, nullptr},
			{0x7F961F9E286FFE59, 0xD2BD519E7BD218B6, 15, 0x0, nullptr},
			{0x93B4B9C88867E463, 0x1764493B657A0C02, 2, 0x0, nullptr},
			{0x99E4E6F30B388818, 0xD821B43D1346C4AB, 1, 0x0, nullptr},
			{0xA6B4D705385ABF96, 0x23B1227313E17FB9, 2, 0x0, nullptr},
			{0xA6B4D805385AC149, 0x23B1217313E17D86, 2, 0x0, nullptr},
			{0xAC62515B1DB63E66, 0x73AE4D5F7266E18F, 13, 0x0, nullptr},
			{0xBDFD491F7D99669D, 0xA86962C33B7A32C6, 5, 0x0, ""},
			{0xC210FFF174E3D934, 0x1B14F43D4AB06413, 11, 0x9BFBC4397583E387, nullptr},
			{0xD47563A2B72602C2, 0x4E3872C5CE9D2885, 15, 0x0, nullptr},
			{0xDCB8B2E6608FA153, 0x1DD9314059AA2DC2, 5, 0x0, ""},
			{0xDD46AC5675D75F84, 0xD2F73C6FFFBD769B, 8, 0x0, nullptr},
			{0xDFBCD98A695907C3, 0xF1F90F57B866E564, 15, 0x0, nullptr},
			{0xE3B5A925C3DCC958, 0xD41204BE142DD343, 2, 0x1, nullptr},
			{0xE50340DD30A7084A, 0xE1E1C65B1ADC6DBB, 3, 0x41700000, nullptr},
			{0xE78234BD1C23D8BF, 0x844843D1A29D9FF2, 1, 0x1, nullptr},
			{0xF8890A0D78856831, 0x8841AB692C6AD2AE, 8, 0x0, nullptr},
			{0xFD2C75A5FAFAD8B8, 0x6039E370B22FFB23, 15, 0x0, nullptr},
		};

		std::uint64_t bare_hash(const std::uint64_t hash)
		{
			return hash & 0x7FFFFFFFFFFFFFFF;
		}

		unsigned int hash_bundle_string(const std::string_view string)
		{
			auto hash = 0u;
			for (const auto character : string)
			{
				hash = (hash * 0x1000193) ^ static_cast<unsigned char>(character);
			}

			return hash;
		}

		target::ScriptBundleString* create_string(const std::string_view string, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate<target::ScriptBundleString>();
			result->value = allocator.duplicate_string(std::string(string));
			const auto hash = hash_bundle_string(string);
			std::memcpy(result->unknown8, &hash, sizeof(hash));
			return result;
		}

		target::ScriptBundleValue* find_value(const target::ScriptBundleData& data, const std::uint64_t key)
		{
			const auto keys = std::span(data.keys, data.count);
			const auto position = std::ranges::find(keys, key);
			return position != keys.end() ? &data.values[position - keys.begin()] : nullptr;
		}

		target::ScriptBundleValue create_value(const map_info_field& field, const MapInfo& source, utils::memory::allocator& allocator)
		{
			target::ScriptBundleValue result{};
			result.type = static_cast<target::ScriptBundleValueType>(field.type);
			std::memcpy(result.data.raw, &field.value, sizeof(field.value));

			if (field.type == target::SCRIPT_BUNDLE_VALUE_STRING)
			{
				result.data.string = create_string(field.key == map_info_map_name ? source.mapName : field.string, allocator);
			}
			else if (field.type == target::SCRIPT_BUNDLE_VALUE_UNKNOWN8)
			{
				result.data.unknown8 = allocator.allocate<target::ScriptBundleUnknown8>();
				result.data.unknown8->type = target::SCRIPT_BUNDLE_VALUE_OBJECT;
			}

			return result;
		}

		void set_list_types(target::ScriptBundleData& data)
		{
			for (auto i = 0u; i < data.count; i++)
			{
				auto& value = data.values[i];
				if (value.type == target::SCRIPT_BUNDLE_VALUE_OBJECT && value.data.object)
				{
					set_list_types(*value.data.object);
				}
				else if (value.type == target::SCRIPT_BUNDLE_VALUE_UNKNOWN8 && value.data.unknown8 && !value.data.unknown8->valueCount)
				{
					value.data.unknown8->type = target::SCRIPT_BUNDLE_VALUE_OBJECT;
				}
			}
		}

		void convert_influencers(const target::ScriptBundleData& data, utils::memory::allocator& allocator)
		{
			const auto* influencers = find_value(data, map_info_influencers);
			const auto* list = influencers ? find_value(*influencers->data.object, map_info_influencer_list) : nullptr;
			if (!list || !list->data.unknown8->valueCount)
			{
				return;
			}

			list->data.unknown8->valueCount = 1;
			if (auto* name = find_value(*list->data.unknown8->values[0].object, map_info_influencer_name))
			{
				name->data.string = create_string("influencer_map_maps_sat_ffa_global_override", allocator);
			}
		}

		void convert_data(const MapInfo& source, target::ScriptBundleData& result, utils::memory::allocator& allocator)
		{
			target::ScriptBundleData converted{};
			misc::convert_bundle_data(source.data, converted, allocator);

			std::map<std::uint64_t, std::pair<std::uint64_t, target::ScriptBundleValue>> fields;
			for (auto i = 0u; i < converted.count; i++)
			{
				if (std::ranges::find(removed_keys, converted.keys[i]) == std::end(removed_keys))
				{
					fields[converted.keys[i]] = {converted.unknown8[i], converted.values[i]};
				}
			}

			for (const auto& field : stock_fields)
			{
				fields[field.key] = {field.key_1, create_value(field, source, allocator)};
			}

			result.count = static_cast<unsigned int>(fields.size());
			result.keys = allocator.allocate_array<std::uint64_t>(fields.size());
			result.unknown8 = allocator.allocate_array<std::uint64_t>(fields.size());
			result.values = allocator.allocate_array<target::ScriptBundleValue>(fields.size());

			auto index = 0u;
			for (const auto& [key, field] : fields)
			{
				result.keys[index] = key;
				result.unknown8[index] = field.first;
				result.values[index] = field.second;
				index++;
			}

			set_list_types(result);
			convert_influencers(result, allocator);
		}

		std::set<std::uint64_t> get_texts(const MapInfo& asset)
		{
			std::set<std::uint64_t> result;
			for (auto i = 0u; i < asset.data.count; i++)
			{
				const auto& value = asset.data.values[i];
				if (value.type == SCRIPT_BUNDLE_VALUE_LOCALIZED)
				{
					std::uint64_t hash{};
					std::memcpy(&hash, value.data.raw, sizeof(hash));
					result.emplace(bare_hash(hash));
				}
			}

			return result;
		}

		std::set<std::uint64_t> get_movies(const MapInfo& asset)
		{
			std::set<std::uint64_t> result;
			for (auto i = 0u; i < asset.data.count; i++)
			{
				const auto& value = asset.data.values[i];
				if (asset.data.keys[i] == map_info_loading_movie && value.data.string && value.data.string->value && *value.data.string->value)
				{
					result.emplace(bare_hash(xhash_named(value.data.string->value).value));
				}
			}

			return result;
		}

		void dump_zone_assets(const std::string& zone_name, const XAssetType type, const std::set<std::uint64_t>& names, const shared_assets::dump_function& dump_asset)
		{
			const auto path = game_files::find_zone(zone_name);
			if (!path || names.empty())
			{
				return;
			}

			const auto db = db_create();
			db_scope _(*db);
			std::string failure;
			const auto zone = load_zone(*path, {}, &failure);
			for (const auto& asset : zone->assets)
			{
				if (asset.type == type && !asset.referenced && asset.header && names.contains(bare_hash(xhash_from_name(get_asset_name(type, asset.header)).value)))
				{
					dump_asset(asset.type, asset.header);
				}
			}
		}
	}

	void dump(MapInfo* asset)
	{
		utils::memory::allocator allocator;

		target::MapInfo result{};
		result.name.value = asset->name.value;
		result.unknown8[0] = asset->mapName;
		result.unknown8[1] = asset->gameTypes;
		result.unknown8[2] = asset->scriptFolder;
		result.unknown8[3] = asset->unknown20;
		result.unknown8[4] = asset->constBaselines;
		result.unknown8[5] = asset->loadingImage;
		result.image = reference<target::GfxImage>(asset->unknown38);
		result.unknown40 = asset->previewImage;
		result.unknown48 = asset->unknown48;
		copy_field(result.unknown58, asset->unknown50);
		std::memcpy(&result.unknown74[0], &asset->unknown6C[0], sizeof(result.unknown74[0]));
		std::memcpy(&result.unknown74[2], &asset->unknown6C[4], 4 * sizeof(result.unknown74[2]));
		result.unknown8C = asset->unknown80;
		convert_data(*asset, result.data, allocator);

		dump_target<target::map_info>(target::ASSET_TYPE_MAPINFO, &result);
	}

	void dump_map(const std::string& map, const shared_assets::dump_function& dump_asset)
	{
		const auto load_zone_name = "load_" + map;
		const auto load_path = game_files::find_zone(load_zone_name);
		const auto path = load_path ? load_path : game_files::find_zone("global");

		const auto name = bare_hash(xhash_named(map).value);
		auto found = false;
		std::set<std::uint64_t> texts;
		std::set<std::uint64_t> movies;
		if (path)
		{
			const auto db = db_create();
			db_scope _(*db);
			std::string failure;
			const auto zone = load_zone(*path, {}, &failure);
			std::set<std::uint64_t> images;
			for (const auto& asset : zone->assets)
			{
				const auto* map_info = static_cast<MapInfo*>(asset.header);
				if (asset.type != ASSET_TYPE_MAPINFO || asset.referenced || bare_hash(map_info->name.value) != name)
				{
					continue;
				}

				found = true;
				texts = get_texts(*map_info);
				movies = get_movies(*map_info);
				if (map_info->unknown38)
				{
					images.emplace(bare_hash(map_info->unknown38->name.value));
				}

				dump_asset(asset.type, asset.header);
			}

			for (const auto& asset : zone->assets)
			{
				if (asset.type == ASSET_TYPE_IMAGE && !asset.referenced && images.contains(bare_hash(static_cast<GfxImage*>(asset.header)->name.value)))
				{
					dump_asset(asset.type, asset.header);
				}
			}
		}

		if (!found)
		{
			ZONETOOL_WARNING("T10 zones have no map info for \"%s\", synthesizing fallback SAT MapInfo", map.data());
			MapInfo synthetic{};
			synthetic.name = xhash_named(map);
			synthetic.mapName = map.data();
			synthetic.gameTypes = "war dom sd dm control koth conf gun";
			synthetic.scriptFolder = "scripts/mp/maps";
			synthetic.constBaselines = "mp/constbaselines";
			synthetic.loadingImage = "";
			synthetic.unknown80 = 0xC8;
			dump(&synthetic);
			return;
		}

		dump_zone_assets(load_zone_name, ASSET_TYPE_MOVIE, movies, dump_asset);
		dump_zone_assets(load_zone_name, ASSET_TYPE_LOCALIZE_ENTRY, texts, dump_asset);
		dump_zone_assets("global_shared_mp", ASSET_TYPE_MOVIE, movies, dump_asset);
		for (const auto* language : {"eng_", "ens_"})
		{
			for (const auto* zone : {load_zone_name.data(), "global", "code_post_gfx"})
			{
				dump_zone_assets(std::string(language) + zone, ASSET_TYPE_LOCALIZE_ENTRY, texts, dump_asset);
			}
		}
	}
}
