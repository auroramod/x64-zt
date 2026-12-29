#pragma once

#include "techset_features.hpp"

namespace zonetool::t10::converter::sat::techset_catalog
{
	struct signature
	{
		std::string layout;
		std::string flags;
		std::string type;
		std::string global_flags;
		std::string layer_flags;
	};

	struct techset
	{
		std::uint64_t name;
		techset_features features;
		std::array<unsigned int, 8> layout;
	};

	using techset_counts = std::map<std::uint64_t, std::size_t>;

	struct catalog
	{
		std::unordered_map<std::string, techset_counts> techsets;
		std::map<std::uint64_t, std::map<std::string, std::size_t>> features;
		std::map<std::uint64_t, std::string> map_techset_zones;
		std::map<std::uint64_t, bool> blended; // techsets of loaded zones
	};

	struct techset_layout
	{
		std::array<unsigned int, 8> masks;
		unsigned int layer_count;
	};

	struct donor_map
	{
		std::string name;
		std::string source;
	};

	bool is_blended(const MaterialTechniqueSet& techset);
	bool is_blended(const target::MaterialTechniqueSet& techset);
	std::map<std::uint64_t, std::string> get_map_techsets();
	std::optional<techset_layout> find_layout(std::uint64_t techset);
	techset get_techset(std::uint64_t techset);
	int get_layout_distance(const techset_layout& a, const techset_layout& b);
	std::filesystem::path get_target_path(const std::string& name);
	bool dump_unmounted_shaders(const target::MaterialTechniqueSet& techset);
	bool has_same_layout(const Material& source, const target::Material& converted);
	bool has_twin(const Material& source);
	std::optional<techset> find_techset(const Material& source, const target::Material& converted);
	std::string dump_techsets(const std::string& zone_name, std::string csv = {});
}
