#include <std_include.hpp>

#include "../include.hpp"
#include "keyvaluepairs.hpp"

namespace zonetool::iw9::converter::jup::keyvaluepairs
{
	namespace
	{
		void add_xpak_names(std::vector<std::string>& names, std::string name)
		{
			if (name.ends_with("_shader_default"))
			{
				return;
			}

			if (const auto pos = name.find("mp22"); pos != std::string::npos)
			{
				name.replace(pos, 4, "mp23");
			}

			names.emplace_back(name);
			if (name.ends_with("_ccs"))
			{
				names.emplace_back(name + "_cdn");
			}
		}

		bool has_pair(const std::vector<zonetool::jup::KeyValuePair>& pairs, const unsigned int key, const std::string_view value)
		{
			return std::ranges::any_of(pairs, [key, value](const auto& pair)
			{
				return pair.keyHash == key && pair.value && pair.value == value;
			});
		}

		void append_jup_xpaks(std::vector<zonetool::jup::KeyValuePair>& pairs, utils::memory::allocator& allocator)
		{
			const char* common_xpaks[]
			{
				"common23",
				"common23_cdn",
				"common23_ccs",
				"common23_ccs_cdn",
				"common23_cdn_stub",
			};

			const char* shared_xpaks[]
			{
				"codhq_shared",
				"boot_shared",
				"codhq_shared_cdn",
				"codhq_shared_cdn_stub",
				"boot_shared_cdn",
				"boot_shared_cdn_stub",
				"boot_shared_ccs",
				"boot_shared_ccs_cdn",
				"codhq_shared_ccs",
				"codhq_shared_ccs_cdn",
				"map_shared",
				"map_shared_cdn",
				"map_shared_ccs",
				"map_shared_ccs_cdn",
				"map_shared_cdn_stub",
			};

			for (const auto* name : common_xpaks)
			{
				if (!has_pair(pairs, zonetool::jup::KVP_XPAK_READ, name))
				{
					pairs.emplace_back(zonetool::jup::KeyValuePair{zonetool::jup::KVP_XPAK_READ, allocator.duplicate_string(name)});
				}
			}

			for (const auto* name : shared_xpaks)
			{
				if (!has_pair(pairs, zonetool::jup::KVP_XPAK_SHARED_READ, name))
				{
					pairs.emplace_back(zonetool::jup::KeyValuePair{zonetool::jup::KVP_XPAK_SHARED_READ, allocator.duplicate_string(name)});
				}
			}
		}
	}

	void dump(KeyValuePairs* asset)
	{
		utils::memory::allocator allocator;

		std::vector<zonetool::jup::KeyValuePair> pairs;
		bool has_xpak_read = false;
		for (auto i = 0; i < asset->numVariables; i++)
		{
			const auto& pair = asset->keyValuePairs[i];
			if (pair.keyHash != zonetool::jup::KVP_XPAK_READ || !pair.value)
			{
				pairs.emplace_back(zonetool::jup::KeyValuePair{pair.keyHash, pair.value});
				continue;
			}

			has_xpak_read = true;
			std::vector<std::string> names;
			add_xpak_names(names, pair.value);
			for (const auto& name : names)
			{
				pairs.emplace_back(zonetool::jup::KeyValuePair{pair.keyHash, allocator.duplicate_string(name)});
			}
		}

		if (has_xpak_read)
		{
			append_jup_xpaks(pairs, allocator);
		}

		zonetool::jup::KeyValuePairs converted{};
		converted.name.value = asset->name.value;
		converted.numVariables = static_cast<int>(pairs.size());
		converted.keyValuePairs = pairs.data();

		zonetool::jup::key_value_pairs::dump(&converted);
		add_csv_row(zonetool::jup::type_to_string(zonetool::jup::ASSET_TYPE_KEY_VALUE_PAIRS), zonetool::jup::get_asset_name(zonetool::jup::ASSET_TYPE_KEY_VALUE_PAIRS, &converted));
	}

	std::string dump_zone(const std::string& zone_name)
	{
		utils::memory::allocator allocator;
		std::vector<zonetool::jup::KeyValuePair> pairs;
		pairs.emplace_back(zonetool::jup::KeyValuePair{zonetool::jup::KVP_XPAK_READ, allocator.duplicate_string(zone_name)});
		append_jup_xpaks(pairs, allocator);

		zonetool::jup::KeyValuePairs result{};
		result.name = zonetool::jup::xhash(zone_name);
		result.numVariables = static_cast<int>(pairs.size());
		result.keyValuePairs = pairs.data();
		zonetool::jup::key_value_pairs::dump(&result);
		return zonetool::jup::get_asset_name(zonetool::jup::ASSET_TYPE_KEY_VALUE_PAIRS, &result);
	}
}
