#include <std_include.hpp>
#include "techset_catalog.hpp"
#include "material.hpp"
#include "misc.hpp"
#include "native_material.hpp"
#include "streamed_data.hpp"

#include <io/filesystem.hpp>
#include <io/game_files.hpp>
#include <utils/io.hpp>

namespace zonetool::t10::converter::sat::techset_catalog
{
	namespace
	{
		// TODO: stock SAT techsets chosen by material data; replace with a native techset port
		const std::vector<donor_map> donor_maps = {
			{"mp_sat_co_rm_firingrange2", "mp_t10_rm_firingrange2"},
			{"mp_sat_co_rm_grind", "mp_t10_rm_grind"},
			{"mp_sat_co_rm_hacienda_alt", "mp_t10_rm_hacienda_alt"},
			{"mp_sat_co_rm_veiled", "mp_t10_rm_veiled"},
			{"mp_sat_co_sm_flat", "mp_t10_sm_flat"},
			{"mp_sat_ob_gemini", ""},
			{"mp_sat_rm_raid", ""},
		};

		const std::vector<std::string> common_zones = {"code_post_gfx", "techsets_global", "techsets_global_shared_mp", "techsets_global_stream_mp"};

		std::set<std::uint64_t> used_techsets;
		std::set<std::uint64_t> decal_techsets;

		std::uint64_t bare_hash(const std::uint64_t name)
		{
			return name & 0x7FFFFFFFFFFFFFFF;
		}

		std::optional<material_constant> find_constant(const target::Material& material, const unsigned int slot)
		{
			for (auto i = 0u; i < material.constantSlotCount; i++)
			{
				if (static_cast<unsigned char>(material.constantSlots[i]) == slot)
				{
					material_constant result;
					copy_field(result, material.constantTable[material.constantSlots[i] >> 8]);
					return result;
				}
			}

			return {};
		}

		signature get_signature(const target::Material& material)
		{
			signature result;
			for (const auto word : material.bufferLayout->unknown0)
			{
				result.layout += std::format("{:08x}", word);
			}

			result.layout += std::format(".{}", material.layerCount);
			result.flags = std::format("{:08x}", static_cast<unsigned int>(material.unknown18));
			result.type = std::format("{:02x}", static_cast<unsigned char>(material.unknown6F[3]));
			const auto global = find_constant(material, 0x08).value_or(material_constant{});
			result.global_flags = std::format("{:08x}{:08x}{:08x}", global[1], global[2], global[3]);
			for (auto layer = 0u; layer < material.layerCount; layer++)
			{
				const auto flags = find_constant(material, 0x5A + layer * 0x0B).value_or(material_constant{});
				result.layer_flags += std::format("{:08x}{:08x}", flags[0], flags[1]);
			}

			return result;
		}

		std::array<std::string, 6> get_keys(const signature& value)
		{
			const auto exact = value.layout + "." + value.flags + "." + value.type;
			return {
				"0." + exact + "." + value.global_flags + "." + value.layer_flags,
				"1." + exact + "." + value.layer_flags,
				"2." + exact + "." + value.global_flags,
				"3." + exact,
				"4." + value.layout + "." + value.flags,
				"5." + value.layout,
			};
		}

		std::vector<std::string> get_source_keys(const std::uint64_t techset, const signature& value)
		{
			const auto keys = get_keys(value);
			const auto prefix = std::format("{:016x}.", techset);
			return {prefix + keys[0], prefix + keys[1], prefix + keys[2], prefix + keys[3]};
		}

		std::string get_source_key(const std::uint64_t techset)
		{
			return std::format("{:016x}", techset);
		}

		std::string get_name_key(const std::uint64_t material, const unsigned int layer_count)
		{
			return std::format("n.{:016x}.{}", material, layer_count);
		}

		std::string get_features(const target::Material& material)
		{
			const auto global = find_constant(material, 0x08).value_or(material_constant{});
			return std::format("{} {} {}", static_cast<unsigned char>(material.unknown6F[3]), global[2] & 0x73200000, global[3] & 0x5C);
		}

		bool has_techset(const target::Material& material)
		{
			return !(material.unknown18 & target::MATERIAL_UNKNOWN18_DECAL_VOLUME) && material.techniqueSet && material.bufferLayout;
		}

		void add_common_zone(catalog& result, const std::string& name)
		{
			const auto db = db_create();
			db_scope _(*db);

			const auto zone = target::load_zone(get_target_path(name));
			for (const auto& asset : zone->assets)
			{
				if (asset.type == target::ASSET_TYPE_TECHNIQUE_SET && !asset.referenced)
				{
					const auto& techset = *static_cast<target::MaterialTechniqueSet*>(asset.header);
					result.blended.try_emplace(bare_hash(techset.name.value), is_blended(techset));
				}
			}
		}

		void add_target_zone(catalog& result, const std::string& name, std::unordered_map<std::uint64_t, std::uint64_t>& materials)
		{
			const auto db = db_create();
			db_scope _(*db);

			const auto zone = target::load_zone(get_target_path(name));
			for (const auto& asset : zone->assets)
			{
				if (asset.referenced)
				{
					continue;
				}

				if (asset.type == target::ASSET_TYPE_TECHNIQUE_SET)
				{
					const auto& techset = *static_cast<target::MaterialTechniqueSet*>(asset.header);
					result.map_techset_zones.try_emplace(bare_hash(techset.name.value), name);
					result.blended.try_emplace(bare_hash(techset.name.value), is_blended(techset));
				}

				const auto* material = asset.type == target::ASSET_TYPE_MATERIAL ? static_cast<target::Material*>(asset.header) : nullptr;
				if (!material || !has_techset(*material))
				{
					continue;
				}

				const auto techset = bare_hash(material->techniqueSet->name.value);
				materials.emplace(bare_hash(material->name.value), techset);
				result.features[techset][get_features(*material)]++;
				result.techsets[get_name_key(bare_hash(material->name.value), material->layerCount)][techset]++;
				for (const auto& key : get_keys(get_signature(*material)))
				{
					result.techsets[key][techset]++;
				}
			}
		}

		void add_source_zone(catalog& result, const std::string& name, const std::unordered_map<std::uint64_t, std::uint64_t>& materials)
		{
			const auto path = game_files::find_zone(name);
			if (!path)
			{
				ZONETOOL_WARNING("\"%s\" not found, its techsets are not used", name.data());
				return;
			}

			const auto db = db_create();
			db_scope _(*db);

			const auto zone = load_zone(*path);
			for (const auto& asset : zone->assets)
			{
				auto* material = asset.type == ASSET_TYPE_MATERIAL && !asset.referenced ? static_cast<Material*>(asset.header) : nullptr;
				const auto partner = material ? materials.find(bare_hash(material->name.value)) : materials.end();
				if (partner == materials.end() || !material->techniqueSet)
				{
					continue;
				}

				utils::memory::allocator allocator;
				const auto converted = material::convert(material, nullptr, allocator);
				if (!converted.bufferLayout)
				{
					continue;
				}

				const auto techset = bare_hash(material->techniqueSet->name.value);
				result.techsets[get_source_key(techset)][partner->second]++;
				for (const auto& key : get_source_keys(techset, get_signature(converted)))
				{
					result.techsets[key][partner->second]++;
				}
			}
		}

		std::string get_file_signature(const std::optional<std::filesystem::path>& path)
		{
			return path && std::filesystem::exists(*path) ? std::format(" {}", std::filesystem::file_size(*path)) : " -";
		}

		std::string get_cache_signature()
		{
			std::string result = "version 4\n";
			for (const auto& name : common_zones)
			{
				result += name + get_file_signature(get_target_path(name)) + "\n";
			}

			for (const auto& map : donor_maps)
			{
				result += map.name + get_file_signature(get_target_path(map.name));
				result += map.source.empty() ? "\n" : get_file_signature(game_files::find_zone(map.source)) + "\n";
			}

			return result;
		}

		std::optional<catalog> read_cache(const std::string& signature)
		{
			std::string data;
			if (!utils::io::read_file(filesystem::get_cache_path("sat_techsets.txt"), &data) || !data.starts_with(signature))
			{
				return {};
			}

			catalog result;
			std::istringstream stream(data.substr(signature.size()));
			std::string line;
			while (std::getline(stream, line))
			{
				const auto fields = utils::string::split(line, ' ');
				const auto techset = std::strtoull(fields.at(1).data(), nullptr, 16);
				if (fields[0] == "z")
				{
					result.map_techset_zones.emplace(techset, fields.at(2));
				}
				else if (fields[0] == "b")
				{
					result.blended.emplace(techset, fields.at(2) == "1");
				}
				else if (fields[0] == "f")
				{
					result.features[techset][std::format("{} {} {}", fields.at(2), fields.at(3), fields.at(4))] = std::stoull(fields.at(5));
				}
				else
				{
					result.techsets[fields.at(2)][techset] = std::stoull(fields.at(3));
				}
			}

			return result;
		}

		void write_cache(const std::string& signature, const catalog& value)
		{
			auto data = signature;
			for (const auto& [key, techsets] : value.techsets)
			{
				for (const auto& [techset, count] : techsets)
				{
					data += std::format("m {:016x} {} {}\n", techset, key, count);
				}
			}

			for (const auto& [techset, features] : value.features)
			{
				for (const auto& [text, count] : features)
				{
					data += std::format("f {:016x} {} {}\n", techset, text, count);
				}
			}

			for (const auto& [techset, zone] : value.map_techset_zones)
			{
				data += std::format("z {:016x} {}\n", techset, zone);
			}

			for (const auto& [techset, blended] : value.blended)
			{
				data += std::format("b {:016x} {:d}\n", techset, blended);
			}

			utils::io::write_file(filesystem::get_cache_path("sat_techsets.txt"), data);
		}

		catalog load_catalog()
		{
			const auto signature = get_cache_signature();
			if (auto cached = read_cache(signature))
			{
				return std::move(*cached);
			}

			catalog result;
			std::ranges::for_each(common_zones, [&](const std::string& name) { add_common_zone(result, name); });
			for (const auto& map : donor_maps)
			{
				ZONETOOL_INFO("Reading the techsets of \"%s\"...", map.name.data());
				std::unordered_map<std::uint64_t, std::uint64_t> materials;
				add_target_zone(result, "techsets_" + map.name, materials);
				add_target_zone(result, map.name, materials);
				if (!map.source.empty())
				{
					add_source_zone(result, map.source, materials);
				}
			}

			write_cache(signature, result);
			return result;
		}

		const catalog& get_catalog()
		{
			static const auto result = load_catalog();
			return result;
		}

		techset_counts select_loaded(techset_counts techsets, const std::optional<bool> blended)
		{
			std::erase_if(techsets, [&](const auto& entry)
			{
				const auto loaded = get_catalog().blended.find(entry.first);
				return loaded == get_catalog().blended.end() || (blended && loaded->second != *blended);
			});
			return techsets;
		}

		techset_counts find_key(const std::string& key, const std::optional<bool> blended)
		{
			const auto entry = get_catalog().techsets.find(key);
			return entry == get_catalog().techsets.end() ? techset_counts{} : select_loaded(entry->second, blended);
		}

		std::optional<bool> find_blended(const Material& source)
		{
			const auto* techset = native_shaders::find_source_techset(source);
			return techset ? std::optional(is_blended(*techset)) : std::nullopt;
		}

		int get_distance(const std::string& a, const std::string& b)
		{
			const auto digit = [](const char value) { return static_cast<unsigned int>(value <= '9' ? value - '0' : value - 'a' + 10); };
			auto result = 0;
			for (std::size_t i = 0; i < a.size(); i++)
			{
				result += a[i] == b[i] ? 0 : std::popcount(digit(a[i]) ^ digit(b[i]));
			}

			return result;
		}

		bool has_ground_tint(const std::string& layout_key)
		{
			return std::stoul(layout_key.substr(18, 8), nullptr, 16) & 0x03C00000; // constants 0x46 to 0x49
		}

		techset_counts find_nearest(const std::string& key, const std::optional<bool> blended)
		{
			techset_counts result;
			auto best = std::numeric_limits<int>::max();
			for (const auto& [candidate, techsets] : get_catalog().techsets)
			{
				if (candidate.size() != key.size() || !candidate.starts_with("5.") || candidate.back() != key.back()
					|| (has_ground_tint(key) && !has_ground_tint(candidate)))
				{
					continue;
				}

				const auto distance = get_distance(candidate, key);
				if (auto loaded = distance < best ? select_loaded(techsets, blended) : techset_counts{}; !loaded.empty())
				{
					best = distance;
					result = std::move(loaded);
				}
			}

			return result;
		}

		techset_counts find_same_layout(const Material& source, const target::Material& converted)
		{
			const auto blended = find_blended(source);
			const auto source_techset = bare_hash(source.techniqueSet->name.value);
			const auto signature = get_signature(converted);
			const auto keys = get_keys(signature);
			auto candidates = get_source_keys(source_techset, signature);
			candidates.insert(candidates.begin(), get_name_key(bare_hash(source.name.value), converted.layerCount));
			candidates.insert(candidates.end(), keys.begin(), keys.end());
			candidates.emplace_back(get_source_key(source_techset));
			for (const auto& key : candidates)
			{
				if (auto techsets = find_key(key, blended); !techsets.empty())
				{
					return techsets;
				}
			}

			return {};
		}

		techset_counts find_techsets(const Material& source, const target::Material& converted)
		{
			if (auto techsets = find_same_layout(source, converted); !techsets.empty())
			{
				return techsets;
			}

			ZONETOOL_WARNING("material \"%s\": no SAT techset has the same layout, the nearest layout is used", xhash_name(source.name).data());
			const auto key = get_keys(get_signature(converted)).back();
			auto techsets = find_nearest(key, find_blended(source));
			return techsets.empty() ? find_nearest(key, {}) : techsets;
		}

		const std::unordered_map<std::uint64_t, techset_layout>& get_layouts()
		{
			static const auto layouts = []
			{
				std::unordered_map<std::uint64_t, techset_layout> result;
				for (const auto& [key, techsets] : get_catalog().techsets)
				{
					if (!key.starts_with("5."))
					{
						continue;
					}

					techset_layout layout{.layer_count = static_cast<unsigned int>(std::stoul(key.substr(67)))};
					for (std::size_t i = 0; i < layout.masks.size(); i++)
					{
						layout.masks[i] = std::stoul(key.substr(2 + i * 8, 8), nullptr, 16);
					}

					for (const auto& [name, count] : techsets)
					{
						result.emplace(name, layout);
					}
				}

				return result;
			}();

			return layouts;
		}

		techset_features get_techset_features(const std::uint64_t techset)
		{
			const auto& features = get_catalog().features.at(techset);
			const auto fields = utils::string::split(std::ranges::max_element(features, {}, [](const auto& entry) { return entry.second; })->first, ' ');
			return {
				static_cast<unsigned char>(std::stoul(fields.at(0))),
				{static_cast<unsigned int>(std::stoul(fields.at(1))), static_cast<unsigned int>(std::stoul(fields.at(2)))},
			};
		}

		void dump_decal_techsets()
		{
			std::set<std::string> zones;
			for (const auto techset : decal_techsets)
			{
				if (const auto zone = get_catalog().map_techset_zones.find(techset); zone != get_catalog().map_techset_zones.end())
				{
					zones.emplace(zone->second);
				}
			}

			std::vector<std::string> names(zones.begin(), zones.end());
			names.insert(names.end(), common_zones.begin(), common_zones.end());
			for (const auto& name : names)
			{
				if (decal_techsets.empty())
				{
					return;
				}

				const auto db = db_create();
				db_scope _(*db);
				const auto zone = target::load_zone(get_target_path(name));
				for (const auto& asset : zone->assets)
				{
					const auto* techset = asset.type == target::ASSET_TYPE_TECHNIQUE_SET && !asset.referenced
						? static_cast<target::MaterialTechniqueSet*>(asset.header) : nullptr;
					if (techset && decal_techsets.erase(bare_hash(techset->name.value)))
					{
						native_shaders::dump_decal_techset(*techset, *db);
					}
				}
			}

			for (const auto techset : decal_techsets)
			{
				ZONETOOL_WARNING("SAT techset hash_%016llx for decals is missing", techset);
			}

			decal_techsets.clear();
		}
	}

	bool has_same_layout(const Material& source, const target::Material& converted)
	{
		return !find_same_layout(source, converted).empty();
	}

	bool is_blended(const MaterialTechniqueSet& techset)
	{
		return std::ranges::any_of(std::views::iota(0u, get_technique_count(&techset)), [&](const unsigned int index)
		{
			return get_technique_type(&techset, index) == TECHNIQUE_SLOT_LIT_BLEND;
		});
	}

	bool is_blended(const target::MaterialTechniqueSet& techset)
	{
		return std::ranges::any_of(std::views::iota(0u, target::get_technique_count(&techset)), [&](const unsigned int index)
		{
			return target::get_technique_type(&techset, index) == target::TECHNIQUE_SLOT_LIT_BLEND;
		});
	}

	std::map<std::uint64_t, std::string> get_map_techsets()
	{
		return get_catalog().map_techset_zones;
	}

	std::optional<techset_layout> find_layout(const std::uint64_t techset)
	{
		const auto layout = get_layouts().find(techset);
		return layout == get_layouts().end() ? std::nullopt : std::optional(layout->second);
	}

	techset get_techset(const std::uint64_t techset)
	{
		return {techset, get_techset_features(techset), get_layouts().at(techset).masks};
	}

	int get_layout_distance(const techset_layout& a, const techset_layout& b)
	{
		auto result = 0;
		for (std::size_t i = 0; i < a.masks.size(); i++)
		{
			result += std::popcount(a.masks[i] ^ b.masks[i]);
		}

		return result;
	}

	std::filesystem::path get_target_path(const std::string& name)
	{
		return sat_folder() / "cod25" / (name + ".ff");
	}

	bool dump_unmounted_shaders(const target::MaterialTechniqueSet& techset)
	{
		auto result = false;
		for (std::size_t i = 0; i < target::get_technique_count(&techset); i++)
		{
			if (!techset.maskedTechniques[i])
			{
				continue;
			}

			for (const auto* shader : techset.maskedTechniques[i]->shaders)
			{
				if (!shader || shader->loadDef.flags & target::SHADER_LOAD_DEF_RESIDENT)
				{
					continue;
				}

				const auto key = target::load_def_stream_key(shader->loadDef);
				const auto package = streamed_data::find_target_package(key);
				if (std::ranges::find(misc::map_packages, package) == misc::map_packages.end())
				{
					result |= streamed_data::dump_entry(key);
				}
			}
		}

		return result;
	}

	bool has_twin(const Material& source)
	{
		return !find_key(get_source_key(bare_hash(source.techniqueSet->name.value)), find_blended(source)).empty();
	}

	std::optional<techset> find_techset(const Material& source, const target::Material& converted)
	{
		const auto techsets = find_techsets(source, converted);
		if (techsets.empty())
		{
			return {};
		}

		const auto name = std::ranges::max_element(techsets, {}, [](const auto& entry) { return entry.second; })->first;
		auto result = get_techset(name);
		if (native_shaders::has_decal_offset(source))
		{
			decal_techsets.emplace(name);
			result.name = bare_hash(target::xhash(native_shaders::get_decal_techset_name(name)).value);
		}
		else
		{
			used_techsets.emplace(name);
		}

		return result;
	}

	std::string dump_techsets(const std::string& zone_name, std::string csv)
	{
		std::map<std::string, std::set<std::uint64_t>> zones;
		for (const auto techset : used_techsets)
		{
			if (const auto zone = get_catalog().map_techset_zones.find(techset); zone != get_catalog().map_techset_zones.end())
			{
				zones[zone->second].emplace(techset);
			}
		}

		std::string region_csv;
		for (const auto& [donor_zone, techsets] : zones)
		{
			const auto db = db_create();
			db_scope _(*db);
			const auto zone = target::load_zone(get_target_path(donor_zone));
			for (const auto& asset : zone->assets)
			{
				if (asset.referenced || asset.type != target::ASSET_TYPE_TECHNIQUE_SET)
				{
					continue;
				}

				auto* techset = static_cast<target::MaterialTechniqueSet*>(asset.header);
				if (techsets.contains(bare_hash(techset->name.value)))
				{
					target::technique_set::dump(techset);
					auto& rows = dump_unmounted_shaders(*techset) ? region_csv : csv;
					rows += std::format("techset,{}\n", target::get_asset_name(target::ASSET_TYPE_TECHNIQUE_SET, techset));
				}
			}
		}

		dump_decal_techsets();
		native_shaders::finish(csv, region_csv);
		used_techsets.clear();
		filesystem::file file("techsets_" + zone_name + ".csv");
		file.open("wb");
		file.write(csv);
		file.close();

		if (!region_csv.empty())
		{
			filesystem::file region_file("region_techsets_" + zone_name + ".csv");
			region_file.open("wb");
			region_file.write(region_csv);
			region_file.close();
		}

		return region_csv;
	}
}
