#pragma once
#include "../iw9.hpp"

namespace zonetool::iw9
{
	class sight_config : public walked_asset<sight_config, SightConfig, ASSET_TYPE_SIGHTCONFIG>
	{
	public:
		static constexpr auto folder = "sightconfig";
		static constexpr auto extension = ".sightconfigb";

		template <typename Walk>
		static void walk(Walk walk, SightConfig& asset);
	};

	extern template class walked_asset<sight_config, SightConfig, ASSET_TYPE_SIGHTCONFIG>;

	class sight_config_template : public walked_asset<sight_config_template, SightConfigTemplate, ASSET_TYPE_SIGHTCONFIGTEMPLATE>
	{
	public:
		static constexpr auto folder = "sightconfigtemplate";
		static constexpr auto extension = ".sightconfigtemplateb";

		template <typename Walk>
		static void walk(Walk walk, SightConfigTemplate& asset);
	};

	extern template class walked_asset<sight_config_template, SightConfigTemplate, ASSET_TYPE_SIGHTCONFIGTEMPLATE>;
}
