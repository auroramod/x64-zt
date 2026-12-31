#pragma once

namespace zonetool::jup::converter::t10::hwconfig
{
	struct dvar_base
	{
		std::string value;
		std::uint32_t type;
	};

	using dvar_base_map = std::unordered_map<std::uint64_t, dvar_base>;

	std::vector<float> get_source_dvar(std::uint64_t dvar);
	void dump(const HwConfig* asset);
	void dump_missing_map_config(const std::string& zone_name);
}
