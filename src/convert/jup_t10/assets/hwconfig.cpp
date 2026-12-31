#include <std_include.hpp>

#include "../include.hpp"
#include "hwconfig.hpp"

namespace zonetool::jup::converter::t10::hwconfig
{
	namespace
	{
		namespace target = zonetool::t10;

		constexpr std::uint64_t base_config_name = 0x04132D201D866462;

		template <typename Node, typename Callback>
		void visit_dvars(const Node& node, const Callback& callback)
		{
			for (auto i = 0u; i < node.dataCount; i++)
			{
				for (auto j = 0u; j < node.data[i].valueCount; j++)
				{
					if (const auto& value = node.data[i].values[j]; value.type == 0 && value.string->hasValue)
					{
						callback(*value.string);
					}
				}
			}
		}

		template <typename Config>
		dvar_base_map read_base(const Config* config)
		{
			dvar_base_map result;
			for (auto i = 0u; i < config->nodeCount; i++)
			{
				visit_dvars(config->nodes[i], [&](const auto& string)
				{
					result.try_emplace(string.dvar, string.value, string.dvarType);
				});
			}

			return result;
		}

		dvar_base_map load_source_base()
		{
			const auto path = game_files::find_zone("code_pre_gfx");
			if (!path)
			{
				throw std::runtime_error("the JUP zone code_pre_gfx is missing");
			}

			const auto is_base = [](const loaded_asset& asset)
			{
				return !asset.referenced && asset.type == ASSET_TYPE_HWCONFIG
					&& bare_hash(static_cast<const HwConfig*>(asset.header)->name.value) == base_config_name;
			};

			const auto database = db_create();
			db_scope scope(*database);
			const auto zone = load_zone(*path, is_base);
			const auto found = std::ranges::find_if(zone->assets, is_base);
			if (found == zone->assets.end())
			{
				throw std::runtime_error("the JUP zone code_pre_gfx has no base hwconfig");
			}

			return read_base(static_cast<const HwConfig*>(found->header));
		}

		dvar_base_map load_target_base()
		{
			const auto is_base = [](const target::loaded_asset& asset)
			{
				return !asset.referenced && asset.type == target::ASSET_TYPE_HWCONFIG
					&& bare_hash(static_cast<const target::HwConfig*>(asset.header)->name.value) == base_config_name;
			};

			const auto loaded = load_t10_zone("code_pre_gfx", is_base);
			const auto found = std::ranges::find_if(loaded.zone->assets, is_base);
			if (found == loaded.zone->assets.end())
			{
				throw std::runtime_error("the T10 zone code_pre_gfx has no base hwconfig");
			}

			return read_base(static_cast<const target::HwConfig*>(found->header));
		}

		const dvar_base_map& source_base()
		{
			static const auto base = load_source_base();
			return base;
		}

		const dvar_base_map& target_base()
		{
			static const auto base = load_target_base();
			return base;
		}

		std::string convert_text(const std::string_view text, const std::uint32_t type)
		{
			const auto is_scalar = !text.empty() && !text.contains(' ');
			return is_scalar && type == target::HW_CONFIG_DVAR_VEC3 ? std::format("{0} {0} {0}", text) : std::string(text);
		}

		target::HwConfigValue make_value(const std::uint64_t dvar, const std::string_view text, utils::memory::allocator& allocator)
		{
			const auto type = target_base().at(dvar).type;
			auto* string = allocator.allocate<target::HwConfigValueString>();
			string->dvar = dvar;
			string->dvarType = static_cast<target::HwConfigDvarType>(type);
			string->hasValue = true;
			string->value = allocator.duplicate_string(convert_text(text, type));

			target::HwConfigValue result{};
			result.type = target::HW_CONFIG_VALUE_STRING;
			result.string = string;
			return result;
		}

		target::HwConfigVarData make_data(const std::vector<target::HwConfigValue>& values, utils::memory::allocator& allocator)
		{
			target::HwConfigVarData result{};
			result.valueCount = static_cast<unsigned int>(values.size());
			result.values = allocator.allocate_array<target::HwConfigValue>(values.size());
			std::ranges::copy(values, result.values);
			return result;
		}

		target::HwConfigVarData convert_data(const HwConfigVarData& source, const HwConfig* config, utils::memory::allocator& allocator)
		{
			std::vector<target::HwConfigValue> values;
			for (auto i = 0u; i < source.valueCount; i++)
			{
				const auto& value = source.values[i];
				if (value.type != HW_CONFIG_VALUE_STRING || !value.string->hasValue)
				{
					ZONETOOL_WARNING("hwconfig \"%s\": a value without text is not converted", xhash_name(config->name).data());
					continue;
				}

				if (!target_base().contains(value.string->dvar))
				{
					ZONETOOL_WARNING("hwconfig \"%s\": T10 has no dvar %016llX", xhash_name(config->name).data(), value.string->dvar);
					continue;
				}

				auto converted = make_value(value.string->dvar, value.string->value, allocator);
				converted.string->hasUnknown10 = value.string->hasUnknown18;
				converted.string->hasUnknown18 = value.string->hasUnknown20;
				converted.string->unknown10 = value.string->unknown18;
				converted.string->unknown18 = value.string->unknown20;
				values.push_back(converted);
			}

			auto result = make_data(values, allocator);
			result.valueNameCount = source.valueNameCount;
			result.valueNames = allocator.allocate_array<target::HwConfigValueName>(source.valueNameCount);
			for (auto i = 0u; i < source.valueNameCount; i++)
			{
				result.valueNames[i].name = source.valueNames[i].name;
				std::memcpy(result.valueNames[i].unknown8, source.valueNames[i].unknown8, sizeof(result.valueNames[i].unknown8));
			}

			return result;
		}

		target::HwConfigNode convert_node(const HwConfigNode& source, const HwConfig* config, utils::memory::allocator& allocator)
		{
			target::HwConfigNode result{};
			result.unknown18 = source.unknown0;
			result.unknown28 = source.unknown4;

			result.dataCount = source.dataCount;
			result.data = allocator.allocate_array<target::HwConfigVarData>(source.dataCount);
			for (auto i = 0u; i < source.dataCount; i++)
			{
				result.data[i] = convert_data(source.data[i], config, allocator);
			}

			result.stringCount = source.stringCount;
			result.strings = allocator.allocate_array<target::HwConfigNodeString>(source.stringCount);
			for (auto i = 0u; i < source.stringCount; i++)
			{
				result.strings[i].property = source.strings[i].property;
				result.strings[i].comparison = source.strings[i].comparison;
				result.strings[i].value = source.strings[i].value;
				result.strings[i].unknown10 = source.strings[i].unknown18;
			}

			result.childCount = source.childCount;
			result.children = allocator.allocate_array<target::HwConfigNode>(source.childCount);
			for (auto i = 0u; i < source.childCount; i++)
			{
				result.children[i] = convert_node(source.children[i], config, allocator);
			}

			return result;
		}

		bool is_unset(const std::string& text)
		{
			return text.starts_with('-');
		}

		std::unordered_map<std::uint64_t, std::string> find_map_dvars()
		{
			std::unordered_map<std::uint64_t, std::string> result;
			db_enum_assets(ASSET_TYPE_HWCONFIG, [&](void* header)
			{
				const auto* config = static_cast<const HwConfig*>(header);
				for (auto i = 0u; config->kind == HW_CONFIG_KIND_MAP && i < config->nodeCount; i++)
				{
					if (!config->nodes[i].stringCount)
					{
						visit_dvars(config->nodes[i], [&](const HwConfigValueString& string) { result.insert_or_assign(string.dvar, string.value); });
					}
				}
			});

			return result;
		}

		target::HwConfigNode make_source_defaults(utils::memory::allocator& allocator)
		{
			const auto map_dvars = find_map_dvars();
			std::map<std::uint64_t, std::string> defaults;
			for (const auto& [dvar, base] : source_base())
			{
				const auto found = target_base().find(dvar);
				if (found != target_base().end() && is_unset(found->second.value) && !is_unset(base.value) && !map_dvars.contains(dvar))
				{
					defaults.emplace(dvar, base.value);
				}
			}

			std::vector<target::HwConfigValue> values;
			for (const auto& [dvar, value] : defaults)
			{
				values.push_back(make_value(dvar, value, allocator));
			}

			target::HwConfigNode result{};
			result.dataCount = 1;
			result.data = allocator.allocate<target::HwConfigVarData>();
			*result.data = make_data(values, allocator);
			return result;
		}

		void dump_target(target::HwConfig& converted)
		{
			target::hw_config::dump(&converted);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_HWCONFIG), target::get_asset_name(target::ASSET_TYPE_HWCONFIG, &converted));
		}
	}

	std::vector<float> get_source_dvar(const std::uint64_t dvar)
	{
		const auto map_dvars = find_map_dvars();
		const auto found = map_dvars.find(dvar);
		std::istringstream stream(found != map_dvars.end() ? found->second : source_base().at(dvar).value);
		return {std::istream_iterator<float>(stream), {}};
	}

	void dump(const HwConfig* asset)
	{
		if (asset->kind != HW_CONFIG_KIND_MAP || asset->groupCount)
		{
			ZONETOOL_WARNING("hwconfig \"%s\" is not a map config, not converted", xhash_name(asset->name).data());
			return;
		}

		utils::memory::allocator allocator;
		target::HwConfig converted{};
		converted.name.value = asset->name.value;
		converted.kind = target::HW_CONFIG_KIND_MAP;
		converted.gameModes = asset->gameModes;
		converted.nodeCount = asset->nodeCount + 1;
		converted.nodes = allocator.allocate_array<target::HwConfigNode>(converted.nodeCount);
		converted.nodes[0] = make_source_defaults(allocator);
		for (auto i = 0u; i < asset->nodeCount; i++)
		{
			converted.nodes[i + 1] = convert_node(asset->nodes[i], asset, allocator);
		}

		dump_target(converted);
	}

	void dump_missing_map_config(const std::string& zone_name)
	{
		auto has_world = false;
		auto has_config = false;
		db_enum_assets(ASSET_TYPE_GFXWORLD, [&](void*) { has_world = true; });
		db_enum_assets(ASSET_TYPE_HWCONFIG, [&](void* header)
		{
			has_config |= static_cast<const HwConfig*>(header)->kind == HW_CONFIG_KIND_MAP;
		});

		if (!has_world || has_config)
		{
			return;
		}

		utils::memory::allocator allocator;
		target::HwConfig converted{};
		converted.name = target::xhash_named("hw_" + zone_name);
		converted.kind = target::HW_CONFIG_KIND_MAP;
		converted.gameModes = 0x7F;
		converted.nodeCount = 1;
		converted.nodes = allocator.allocate<target::HwConfigNode>();
		*converted.nodes = make_source_defaults(allocator);
		dump_target(converted);
	}
}
