#include <std_include.hpp>

#include "../include.hpp"
#include "keyvaluepairs.hpp"

namespace zonetool::jup::converter::t10::keyvaluepairs
{
	namespace
	{
		namespace target = zonetool::t10;

		struct xpak_pack
		{
			const char* name;
			target::KeyValuePairKey key;
		};

		const xpak_pack packs[] = // TODO: stock T10 MP map list (4 maps), not from the source
		{
			{"mp24", target::KVP_XPAK_READ},
			{"boot", target::KVP_XPAK_READ},
			{"codhq", target::KVP_XPAK_READ},
			{"mtx24", target::KVP_XPAK_READ},
			{"codhq24_shared", target::KVP_XPAK_SHARED_READ},
			{"map24_shared", target::KVP_XPAK_SHARED_READ},
		};

		const char* suffixes[] = {"", "_cdn", "_cdn_stub", "_ccs", "_ccs_cdn", "_ccs_cdn_stub", "_tr"};

		const char* find_zone_name(const KeyValuePairs* asset)
		{
			for (auto i = 0; i < asset->numVariables; i++)
			{
				const auto value = asset->keyValuePairs[i].value;
				if (value && xhash(value).value == asset->name.value)
				{
					return value;
				}
			}

			return nullptr;
		}

		std::string dump_pairs(const std::string& prefix, const std::string& zone_name)
		{
			utils::memory::allocator allocator;
			std::vector<target::KeyValuePair> pairs;
			pairs.push_back({allocator.duplicate_string(zone_name), target::KVP_XPAK_READ, 0});
			for (const auto& pack : packs)
			{
				for (const auto suffix : suffixes)
				{
					if (!prefix.empty())
					{
						pairs.push_back({allocator.duplicate_string(prefix + pack.name + suffix), pack.key, 0});
					}

					pairs.push_back({allocator.duplicate_string(std::string(pack.name) + suffix), pack.key, 0});
				}
			}

			const auto result = allocator.allocate<target::KeyValuePairs>();
			result->name.value = xhash(zone_name).value;
			result->numVariables = static_cast<int>(pairs.size());
			result->keyValuePairs = allocator.allocate_array<target::KeyValuePair>(pairs.size());
			std::memcpy(result->keyValuePairs, pairs.data(), pairs.size() * sizeof(target::KeyValuePair));

			target::key_value_pairs::dump(result);
			const auto name = target::get_asset_name(target::ASSET_TYPE_KEY_VALUE_PAIRS, result);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_KEY_VALUE_PAIRS), name);
			return name;
		}
	}

	void dump(KeyValuePairs* asset)
	{
		const auto zone_name = find_zone_name(asset);
		if (!zone_name)
		{
			ZONETOOL_WARNING("keyvaluepairs \"%s\": no xpak entry of its own zone, not converted", xhash_name(asset->name).data());
			return;
		}

		dump_pairs("", zone_name);
	}

	std::string dump_language_zone(const std::string& prefix, const std::string& map_name)
	{
		return dump_pairs(prefix, prefix + map_name);
	}
}
