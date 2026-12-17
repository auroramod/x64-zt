#include <std_include.hpp>

#include "../include.hpp"
#include "netconststrings.hpp"

namespace zonetool::iw9::converter::jup::netconststrings
{
	namespace
	{
		zonetool::jup::NetConstStringType convert_type(const NetConstStringType type)
		{
			if (type > NETCONSTSTRINGTYPE_ROP)
			{
				return static_cast<zonetool::jup::NetConstStringType>(type - NETCONSTSTRINGTYPE_GPR + zonetool::jup::NETCONSTSTRINGTYPE_GPR);
			}

			return static_cast<zonetool::jup::NetConstStringType>(type);
		}

		void dump_converted(zonetool::jup::NetConstStrings* asset)
		{
			zonetool::jup::net_const_strings::dump(asset);
			add_csv_row(zonetool::jup::type_to_string(zonetool::jup::ASSET_TYPE_NET_CONST_STRINGS),
				zonetool::jup::get_asset_name(zonetool::jup::ASSET_TYPE_NET_CONST_STRINGS, asset));
		}
	}

	void dump(NetConstStrings* asset)
	{
		static_assert(sizeof(zonetool::jup::NetConstStrings) == sizeof(NetConstStrings));

		zonetool::jup::NetConstStrings converted{};
		std::memcpy(&converted, asset, sizeof(converted));
		converted.stringType = convert_type(asset->stringType);
		dump_converted(&converted);
	}

	void dump_jup_level_tables()
	{
		const std::pair<zonetool::jup::NetConstStringType, std::uint64_t> tables[]
		{
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN49, 0x5C9587734A348157},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN50, 0x682AADBC8896074D},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN51, 0x17988A080E59F036},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN52, 0x2E806EB493EC230F},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN61, 0x675B61C81F65FAEA},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN62, 0x084B897C427447DD},
			{zonetool::jup::NETCONSTSTRINGTYPE_UNKNOWN63, 0x6AAD6C951E48CAAA},
		}; // TODO: ncs_<tag>_level tags of the JUP-only types

		for (const auto& [type, name] : tables)
		{
			zonetool::jup::NetConstStrings asset{};
			asset.name.value = name;
			asset.stringType = type;
			asset.sourceType = zonetool::jup::NETCONSTSTRINGSOURCE_MAP;
			dump_converted(&asset);
		}
	}
}
