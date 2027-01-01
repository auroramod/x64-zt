#include <std_include.hpp>

#include "../include.hpp"
#include "mapinfo.hpp"

#include <utils/memory.hpp>

namespace zonetool::iw9::converter::jup::mapinfo
{
	namespace
	{
		namespace target = zonetool::jup;

		constexpr auto stock_game_types = "war dom sd dm control koth conf gun team_gun xfire oic hq infect aon cdl_koth cdl_sd cdl_control ctf";

		constexpr map_info_field jup_fields[] = {
			{0x03492908a9b4d408ull, 0x55a6b82843503e54ull, 15, 0x406a35c7493322c9ull},
			{0x05650707d453d15dull, 0x7d9fcf9bd0c2a739ull, 15, 0x40d8ba6cede8bd89ull},
			{0x14316bc4dcb84286ull, 0x00dcf951dfa3d59aull, 5, 0x0ull},
			{0x2b701987084491f0ull, 0x2078dc99d4296ca4ull, 4, 0x0ull},
			{0x34e5f1cfe3101c93ull, 0x8477e52cb3cd51cfull, 15, 0x0ull},
			{0x36cc9fbb671e43bbull, 0x7904c5a1f94b3e9full, 2, 0x0ull},
			{0x387a4b1320961261ull, 0xe8c3588da660f86dull, 1, 0x0ull},
			{0x38bba62fc72a6864ull, 0x8b69c8d5076f9b30ull, 5, 0x0ull},
			{0x38dd2f78156cbfc5ull, 0x46b6ffb1def07a81ull, 15, 0x0ull},
			{0x3b9e7857887a375dull, 0x9b0ed60bede0bd19ull, 5, 0x0ull},
			{0x3d2ef29624b12680ull, 0xe2a96942c36f7d7cull, 15, 0x0ull},
			{0x40323b5cf0b18a9dull, 0xc91d79300405ccc9ull, 1, 0x0ull},
			{0x42e8fb4f1f5ebd10ull, 0x7b990aa92767b74cull, 2, 0x0ull},
			{0x43def064f2c68d5cull, 0x2fa7fc347ee4d248ull, 2, 0x1ull},
			{0x45d620e77ee3a888ull, 0xed7b744b964a7314ull, 15, 0x0ull},
			{0x47991cecac86e796ull, 0x589e0c2e2afab4eaull, 4, 0x0ull},
			{0x47991eecac86eafcull, 0x589e062e2afaa7b8ull, 4, 0x0ull},
			{0x47991fecac86ecafull, 0x589e072e2afaa9ebull, 4, 0x0ull},
			{0x479921ecac86f015ull, 0x589e092e2afaae51ull, 4, 0x0ull},
			{0x4d77e61db3f3ae4aull, 0xb3463b0b517e8576ull, 2, 0x0ull},
			{0x4ea86c65923ac563ull, 0xc4348be9634fdd97ull, 2, 0x0ull},
			{0x4fdb9a9995a3f249ull, 0xd9fcae4b17509cb5ull, 2, 0xffffffffull},
			{0x558df875263728adull, 0xd9e705850c374f79ull, 4, 0x0ull},
			{0x5ca7744a0d9a9809ull, 0x16308019512af385ull, 8, 0x0ull},
			{0x5f2f3d41c971c266ull, 0xdd5f1ceda1154582ull, 5, 0x0ull},
			{0x65e5ee22ce5ab149ull, 0x4cfe4d707898da5dull, 15, 0x0ull},
			{0x71f613b586cd7cb9ull, 0x40ee5bf991f2875dull, 8, 0x0ull},
			{0x73e49611b6003ab6ull, 0xdd123f8d490e1edaull, 15, 0x46a72ee8b11489b5ull},
			{0x781c8946775eb5c0ull, 0x5894534295ca8374ull, 4, 0x0ull},
			{0x781c8b46775eb926ull, 0x5894554295ca87daull, 4, 0x0ull},
			{0x781c8c46775ebad9ull, 0x5894564295ca8a0dull, 4, 0x0ull},
			{0x781c8e46775ebe3full, 0x5894504295ca7cdbull, 4, 0x0ull},
			{0x78d0c20b3a791310ull, 0xbd9c80a159e725b4ull, 5, 0x0ull},
			{0x7bd899bfbecfd121ull, 0x43e060f09bf639b5ull, 15, 0x23293db41dcbffa9ull},
			{0x7f508f05bb464d41ull, 0x907fb182d5b8d93dull, 5, 0x0ull},
			{0x803dd71414313ae6ull, 0xa4002cf448833e5aull, 4, 0x0ull},
			{0x803dd91414313e4cull, 0xa40026f448833128ull, 4, 0x0ull},
			{0x803dda1414313fffull, 0xa40027f44883335bull, 4, 0x0ull},
			{0x803ddc1414314365ull, 0xa40029f4488337c1ull, 4, 0x0ull},
			{0x86efb97a4851033cull, 0x89850130a4dd3458ull, 4, 0x0ull},
			{0x8780560dff75a9e9ull, 0x60699f6be12aea0dull, 1, 0x0ull},
			{0x8aed63dfe5400760ull, 0x95439b09d4d1900cull, 1, 0x0ull},
			{0x8d60a26a785a5db4ull, 0xebdcd36eb8604a20ull, 1, 0x0ull},
			{0x9a16edb228c8b072ull, 0xfe8bdd0a422e8cceull, 8, 0x0ull},
			{0x9c655a1ab8b5e35cull, 0xedda804832ae06c8ull, 5, 0x0ull},
			{0x9d62047380a3ede9ull, 0xf9e628cf36da6985ull, 5, 0x0ull},
			{0xa05edcd4ae6a4c5bull, 0x37219e83534fcf97ull, 2, 0xaull},
			{0xa63edafd9105cbc9ull, 0x735def1bcfa016a5ull, 15, 0x0ull},
			{0xada421cbcaf9d723ull, 0xdb88791a65ed2067ull, 5, 0x0ull},
			{0xb02666a5d2f4d65eull, 0x030394b2ef3e6062ull, 1, 0x0ull},
			{0xbb72880713e443b1ull, 0x4601e79e13ca5475ull, 5, 0x0ull},
			{0xc103a1daef311680ull, 0xf60bfe56c8ed82ccull, 8, 0x0ull},
			{0xc3c2d724cb0161b6ull, 0xa1bbe1ff6e075242ull, 2, 0x0ull},
			{0xc8a4366214a17180ull, 0x0db9eb9bea956894ull, 8, 0x0ull},
			{0xc8f5bab2a1fa62aeull, 0x68d6debb01863622ull, 4, 0x0ull},
			{0xc8f5bcb2a1fa6614ull, 0x68d6d8bb018628f0ull, 4, 0x0ull},
			{0xc8f5bdb2a1fa67c7ull, 0x68d6d9bb01862b23ull, 4, 0x0ull},
			{0xc8f5bfb2a1fa6b2dull, 0x68d6dbbb01862f89ull, 4, 0x0ull},
			{0xcaa6c770cca08d8eull, 0x56d371dd4dd18ddaull, 15, 0x0ull},
			{0xcab6362164709394ull, 0x7feb804040089928ull, 4, 0x0ull},
			{0xcbc6f2fed4b2b040ull, 0x7976699814d8fe44ull, 15, 0x0ull},
			{0xcdf8c2862d40cdcbull, 0xa01735389a5d70d7ull, 8, 0x0ull},
			{0xcf2b4c44fb1c13a0ull, 0xb54f8b48cb70799cull, 4, 0x0ull},
			{0xd1abdf0e7abcd751ull, 0xcea11b0bd8f76b2dull, 8, 0x0ull},
			{0xd47563a2b72602c2ull, 0x8112676ea3c4f98eull, 15, 0x27ffb894c30d6aafull},
			{0xd6c5aeb787eec0eeull, 0xbd25f7755136fe5aull, 2, 0x0ull},
			{0xd7001dc26e64ef9cull, 0xc827d3b5f8946540ull, 15, 0x3edd35c062c8fab7ull},
			{0xda4e067ebf35e35bull, 0xd597fb1aa4a4b7ffull, 8, 0x0ull},
			{0xdbba7a5aa2c429e5ull, 0x86809d53c40db4c1ull, 2, 0xc8ull},
			{0xdbc179599202cb88ull, 0xab1e4ae1e17f7874ull, 2, 0x64ull},
			{0xdfbcd98a695907c3ull, 0x8141b672d3a01417ull, 15, 0x6a3e9234e0d7e26dull},
			{0xe8b7f7786fc2c645ull, 0xa849af145484a601ull, 4, 0x0ull},
			{0xf0e1086e72a35987ull, 0xa97f3c237a6b58abull, 5, 0x0ull},
			{0xf2f2c20443a73eacull, 0x457741770976f0d0ull, 15, 0x0ull},
			{0xf46f5934397f109dull, 0xf2857e6cba8a7c81ull, 2, 0x0ull},
			{0xf5a879fa25bdcccfull, 0x0d0414fbb847802bull, 4, 0x0ull},
			{0xfa52b5700033c38aull, 0xe27d1a769ce1ca2eull, 5, 0x0ull},
			{0xfcb87ec3f1425337ull, 0x2e5d05f456027a13ull, 2, 0x0ull},
			{0xfe052c120ea6de73ull, 0x71a5d5ea615a69a7ull, 4, 0x0ull},
		};

		const ScriptBundleValue* find_value(const ScriptBundleData& data, const std::uint64_t key)
		{
			for (auto i = 0u; i < data.root.entryCount; i++)
			{
				const auto& entry = data.root.entries[i];
				if (!std::memcmp(entry.key, &key, sizeof(key)))
				{
					return &entry.value;
				}
			}

			return nullptr;
		}

		const char* get_string(const ScriptBundleData& data, const std::uint64_t key)
		{
			const auto* value = find_value(data, key);
			if (!value || (value->type != SCRIPT_BUNDLE_VALUE_STRING && value->type != SCRIPT_BUNDLE_VALUE_LOCALIZED))
			{
				return "";
			}

			std::uint64_t offset{};
			std::memcpy(&offset, value->u.raw, sizeof(offset));
			return data.buffer && offset < static_cast<std::uint64_t>(data.bufferSize) ? data.buffer + offset : "";
		}

		const char* first_string(const char* value, const char* fallback)
		{
			return value && *value ? value : fallback;
		}

		std::uint32_t string_hash(const std::string_view value)
		{
			std::uint32_t hash = 0;
			for (const auto c : value)
			{
				hash = (hash * 0x1000193) ^ static_cast<std::uint8_t>(c);
			}

			return hash;
		}

		void set_string(target::ScriptBundleValue& value, const char* string, utils::memory::allocator& allocator)
		{
			value.data.string = allocator.allocate<target::ScriptBundleString>();
			value.data.string->value = string;
			const auto hash = string_hash(string);
			std::memcpy(value.data.string->unknown8, &hash, sizeof(hash));
		}

		void convert_value(const MapInfo& source, const map_info_field& field, target::ScriptBundleValue& value, utils::memory::allocator& allocator)
		{
			value.type = static_cast<target::ScriptBundleValueType>(field.type);
			std::memcpy(value.data.raw, &field.value, sizeof(field.value));

			switch (field.type)
			{
			case target::SCRIPT_BUNDLE_VALUE_UNKNOWN4:
				set_string(value, get_string(source.data, field.key), allocator);
				break;
			case target::SCRIPT_BUNDLE_VALUE_UNKNOWN5:
				if (field.key == map_info_map_name)
				{
					set_string(value, first_string(get_string(source.data, field.key), source.mapName), allocator);
				}
				else
				{
					set_string(value, field.key == map_info_game_types ? stock_game_types : get_string(source.data, field.key), allocator);
				}
				break;
			case target::SCRIPT_BUNDLE_VALUE_UNKNOWN8:
				value.data.unknown8 = allocator.allocate<target::ScriptBundleUnknown8>();
				break;
			default:
				if (const auto* image = field.key == map_info_image ? find_value(source.data, field.key) : nullptr; image && image->type == SCRIPT_BUNDLE_VALUE_HASH)
				{
					std::memcpy(value.data.raw, image->u.raw, sizeof(field.value));
				}
				break;
			}
		}
	}

	void dump(MapInfo* asset)
	{
		const auto* map_name = first_string(asset->mapName, get_string(asset->data, map_info_map_name));
		if (!*map_name)
		{
			ZONETOOL_WARNING("mapinfo \"%s\" has no map name", xhash_name(asset->name).data());
			return;
		}

		asset->mapName = map_name;

		utils::memory::allocator allocator;
		auto* result = allocator.allocate<target::MapInfo>();
		result->name.value = asset->name.value;
		result->mapName = map_name;
		result->displayName = asset->displayName;
		result->gameTypes = stock_game_types;
		result->loadingImage = asset->loadingImage;
		if (asset->image)
		{
			result->image = allocator.allocate<target::GfxImage>();
			result->image->name.value = asset->image->name.value;
		}

		std::memcpy(result->unknown40, asset->unknown40, sizeof(result->unknown40));
		result->unknown68 = 0xC8;

		constexpr auto count = std::size(jup_fields);
		result->data.count = static_cast<unsigned int>(count);
		result->data.keys = allocator.allocate_array<std::uint64_t>(count);
		result->data.unknown10 = allocator.allocate_array<std::uint64_t>(count);
		result->data.values = allocator.allocate_array<target::ScriptBundleValue>(count);
		for (auto i = 0u; i < count; i++)
		{
			result->data.keys[i] = jup_fields[i].key;
			result->data.unknown10[i] = jup_fields[i].key_1;
			convert_value(*asset, jup_fields[i], result->data.values[i], allocator);
		}

		target::map_info::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, result));
		add_loading_asset(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, result));
		if (asset->image)
		{
			add_loading_asset(target::type_to_string(target::ASSET_TYPE_IMAGE), target::asset_name_string(result->image->name));
		}

		for (const auto& value : std::span(result->data.values, count))
		{
			if (value.type == target::SCRIPT_BUNDLE_VALUE_UNKNOWN4)
			{
				add_loading_asset(target::type_to_string(target::ASSET_TYPE_LOCALIZE_ENTRY), target::asset_name_string(target::xhash(value.data.string->value)));
			}
		}
	}

	void dump_fallback(const std::string& map_name)
	{
		utils::memory::allocator allocator;
		const auto loading_image_name = "image_" + map_name + "_loading";
		const auto has_loading_image = db_find_asset(ASSET_TYPE_IMAGE, loading_image_name) != nullptr;

		MapInfo source{};
		source.name = xhash_named(map_name);
		source.mapName = map_name.data();
		source.displayName = map_name.data();
		source.gameTypes = stock_game_types;
		source.loadingImage = has_loading_image ? loading_image_name.data() : "";

		GfxImage source_image{};
		if (has_loading_image)
		{
			source_image.name = xhash_named(loading_image_name);
			source.image = &source_image;
		}

		auto* result = allocator.allocate<target::MapInfo>();
		result->name.value = source.name.value;
		result->mapName = map_name.data();
		result->displayName = map_name.data();
		result->gameTypes = stock_game_types;
		result->loadingImage = source.loadingImage;
		if (source.image)
		{
			result->image = allocator.allocate<target::GfxImage>();
			result->image->name.value = source.image->name.value;
		}

		result->unknown68 = 0xC8;
		constexpr auto count = std::size(jup_fields);
		result->data.count = static_cast<unsigned int>(count);
		result->data.keys = allocator.allocate_array<std::uint64_t>(count);
		result->data.unknown10 = allocator.allocate_array<std::uint64_t>(count);
		result->data.values = allocator.allocate_array<target::ScriptBundleValue>(count);
		for (auto i = 0u; i < count; i++)
		{
			result->data.keys[i] = jup_fields[i].key;
			result->data.unknown10[i] = jup_fields[i].key_1;
			convert_value(source, jup_fields[i], result->data.values[i], allocator);
			if (jup_fields[i].key == map_info_image && result->image)
			{
				const auto hash = result->image->name.value;
				std::memcpy(result->data.values[i].data.raw, &hash, sizeof(hash));
			}
		}

		target::map_info::dump(result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, result));
		add_loading_asset(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, result));
		if (result->image)
		{
			add_loading_asset(target::type_to_string(target::ASSET_TYPE_IMAGE), target::asset_name_string(result->image->name));
		}
	}
}
