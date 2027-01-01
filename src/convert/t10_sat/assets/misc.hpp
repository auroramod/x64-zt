#pragma once

#include "../include.hpp"

namespace zonetool::t10::converter::sat::misc
{
	inline constexpr std::array map_packages = {"mp25", "boot", "codhq25a", "common25"};

	void convert_bundle_data(const ScriptBundleData& source, target::ScriptBundleData& result, utils::memory::allocator& allocator);

	void dump(KeyValuePairs* asset);
	void dump_zone_packs(const std::string& zone_name, const std::string& region);
	void dump(RawFile* asset);
	void dump(MaterialSfxTable* asset);
	void dump(Movie* asset);
	void dump(HwConfig* asset);
	void dump(ScriptBundle* asset);
	void dump(GfxDecalVolumeMask* asset);
}
