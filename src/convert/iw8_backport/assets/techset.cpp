#include <std_include.hpp>
#include "../include.hpp"
#include "techset.hpp"

#include <iw8/zone/loader.hpp>

#include <io/game_files.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

#include <bit>

namespace zonetool::iw8::converter::backport::techset
{
	namespace
	{
		struct techset_name
		{
			std::string prefix;
			std::array<std::uint64_t, 2> masks;
			std::vector<std::string> tail;
		};

		struct target_techset
		{
			std::string zone;
			std::vector<std::uint16_t> textures;
			std::vector<std::uint16_t> constants;
		};

		struct catalog
		{
			std::unordered_map<std::string, target_techset> techsets;
			std::unordered_map<std::string, std::string> shaders;
			std::unordered_map<std::string, std::vector<std::string>> by_prefix;
		};

		std::optional<catalog> target_catalog;
		std::map<std::string, bool> used_techsets;

		bool is_resident_zone(const std::string& zone)
		{
			static const std::unordered_set<std::string> zones
			{
				"code_post_gfx",
				"techsets_common",
				"techsets_common_base_mp",
				"techsets_common_core_mp",
				"techsets_common_mp",
				"techsets_common_stream_mp",
				"techsets_global",
				"techsets_global_core_mp",
				"techsets_global_mp",
				"techsets_global_stream_mp",
			};

			return zones.contains(zone);
		}

		bool is_shader_type(const std::int32_t type)
		{
			return type == ASSET_TYPE_VERTEXSHADER || type == ASSET_TYPE_HULLSHADER || type == ASSET_TYPE_DOMAINSHADER || type == ASSET_TYPE_PIXELSHADER;
		}

		std::string shader_key(const XAssetType type, const std::string_view name)
		{
			return std::format("{},{}", type_to_string(type), name);
		}

		bool parse_hex(const std::string& text, std::uint64_t& value)
		{
			const auto end = text.data() + text.size();
			const auto [ptr, error] = std::from_chars(text.data(), end, value, 16);
			return !text.empty() && error == std::errc{} && ptr == end;
		}

		std::optional<std::size_t> find_mask_index(const std::vector<std::string>& parts)
		{
			for (const auto index : {4u, 5u})
			{
				if (index + 2 >= parts.size())
				{
					continue;
				}

				const auto& token = parts[index];
				if (token.size() < 2 || token[0] != 't' || !std::all_of(token.begin() + 1, token.end(), [](const unsigned char c) { return std::isalnum(c); }))
				{
					continue;
				}

				std::uint64_t mask{};
				if (parse_hex(parts[index + 1], mask) && parse_hex(parts[index + 2], mask))
				{
					return index;
				}
			}

			return {};
		}

		std::string join(const std::vector<std::string>& parts)
		{
			std::string result;
			for (const auto& part : parts)
			{
				result += (result.empty() ? "" : "_") + part;
			}

			return result;
		}

		std::optional<techset_name> parse_name(const std::string& name)
		{
			const auto parts = utils::string::split(name, '_');
			const auto index = find_mask_index(parts);
			if (!index)
			{
				return {};
			}

			techset_name result{};
			result.prefix = join({parts.begin(), parts.begin() + *index + 1});
			parse_hex(parts[*index + 1], result.masks[0]);
			parse_hex(parts[*index + 2], result.masks[1]);
			result.tail.assign(parts.begin() + *index + 3, parts.end());
			return result;
		}

		std::optional<std::string> clear_164_mask_bits(const std::string& name)
		{
			auto parts = utils::string::split(name, '_');
			const auto index = find_mask_index(parts);
			if (!index)
			{
				return {};
			}

			std::uint64_t mask{};
			parse_hex(parts[*index + 1], mask);
			parts[*index + 1] = std::format("{:x}", mask & ~((1ull << 57) | (1ull << 30)));
			return join(parts);
		}

		std::vector<std::uint16_t> get_material_args(const MaterialTechniqueSet* techset, const MaterialArgumentType type)
		{
			std::set<std::uint16_t> indices;
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				if (!technique || !technique->args)
				{
					continue;
				}

				const auto count = static_cast<std::size_t>(technique->perPrimArgCount) + technique->perObjArgCount + technique->stableArgCount + technique->neverArgCount;
				for (std::size_t arg = 0; arg < count; arg++)
				{
					if (technique->args[arg].type == type)
					{
						indices.insert(technique->args[arg].index);
					}
				}
			}

			return {indices.begin(), indices.end()};
		}

		template <typename Callback>
		void with_target_zone(const std::string& zone_name, Callback&& callback)
		{
			const auto path = game_files::find_zone(zone_name);
			if (!path)
			{
				ZONETOOL_WARNING("IW8 1.20 zone \"%s\" is missing", zone_name.data());
				return;
			}

			const auto database = db_create();
			db_scope scope(*database);
			const auto zone = load_zone(*path);
			if (zone->file.iw8_header.xfile_version != 0xFF7)
			{
				throw std::runtime_error(std::format("zone \"{}\" in {} is not an IW8 1.20 zone, set -target_path", zone_name, target_folder().string()));
			}

			callback(*zone);
		}

		void add_entry(std::unordered_map<std::string, std::string>& entries, const std::string& key, const std::string& zone)
		{
			const auto [entry, inserted] = entries.try_emplace(key, zone);
			if (!inserted && is_resident_zone(zone) && !is_resident_zone(entry->second))
			{
				entry->second = zone;
			}
		}

		void add_techset(catalog& result, const MaterialTechniqueSet* techset, const std::string& zone)
		{
			const auto [entry, inserted] = result.techsets.try_emplace(techset->name);
			if (inserted || (is_resident_zone(zone) && !is_resident_zone(entry->second.zone)))
			{
				entry->second = target_techset{zone, get_material_args(techset, MTL_ARG_MATERIAL_TEXTURE), get_material_args(techset, MTL_ARG_MATERIAL_CONST)};
			}
		}

		std::vector<std::string> list_techset_zones()
		{
			std::vector<std::string> zones;
			for (const auto& path : game_files::list_zones())
			{
				const auto name = path.stem().string();
				if (name.starts_with("techsets_") || name == "code_post_gfx")
				{
					zones.emplace_back(name);
				}
			}

			std::ranges::sort(zones);
			return zones;
		}

		std::string catalog_signature(const std::vector<std::string>& zones)
		{
			auto result = std::format("iw8 1.20 techsets 1\nfolder {}\n", target_folder().string());
			for (const auto& zone : zones)
			{
				result += std::format("zone {}\n", zone);
			}

			return result;
		}

		std::string join_indices(const std::vector<std::uint16_t>& indices)
		{
			std::string result;
			for (const auto index : indices)
			{
				result += (result.empty() ? "" : ",") + std::to_string(index);
			}

			return result;
		}

		std::vector<std::uint16_t> split_indices(const std::string& text)
		{
			std::vector<std::uint16_t> result;
			for (const auto& value : utils::string::split(text, ','))
			{
				if (!value.empty())
				{
					result.emplace_back(static_cast<std::uint16_t>(std::stoul(value)));
				}
			}

			return result;
		}

		std::optional<catalog> read_catalog_cache(const std::string& signature)
		{
			std::string data;
			if (!utils::io::read_file(filesystem::get_cache_path("techsets_120.txt"), &data) || !data.starts_with(signature))
			{
				return {};
			}

			catalog result;
			std::istringstream stream(data.substr(signature.size()));
			std::string line;
			while (std::getline(stream, line))
			{
				auto fields = utils::string::split(line, '\t');
				fields.resize(std::max<std::size_t>(fields.size(), 5));
				if (fields[0] == "t")
				{
					result.techsets.try_emplace(fields[2], target_techset{fields[1], split_indices(fields[3]), split_indices(fields[4])});
				}
				else if (fields[0] == "s")
				{
					result.shaders.try_emplace(fields[2], fields[1]);
				}
			}

			return result;
		}

		void write_catalog_cache(const std::string& signature, const catalog& result)
		{
			auto data = signature;
			for (const auto& [name, entry] : result.techsets)
			{
				data += std::format("t\t{}\t{}\t{}\t{}\n", entry.zone, name, join_indices(entry.textures), join_indices(entry.constants));
			}

			for (const auto& [key, zone] : result.shaders)
			{
				data += std::format("s\t{}\t{}\n", zone, key);
			}

			utils::io::write_file(filesystem::get_cache_path("techsets_120.txt"), data);
		}

		catalog scan_catalog(const std::vector<std::string>& zones)
		{
			ZONETOOL_INFO("Reading IW8 1.20 techsets from \"%s\"...", target_folder().string().data());

			catalog result;
			for (const auto& zone_name : zones)
			{
				try
				{
					with_target_zone(zone_name, [&](const loaded_zone& zone)
					{
						for (const auto& asset : zone.assets)
						{
							if (asset.referenced)
							{
								continue;
							}

							if (asset.type == ASSET_TYPE_TECHNIQUE_SET)
							{
								add_techset(result, static_cast<const MaterialTechniqueSet*>(asset.header), zone_name);
							}
							else if (is_shader_type(asset.type))
							{
								add_entry(result.shaders, shader_key(asset.type, get_asset_name(asset.type, asset.header)), zone_name);
							}
						}
					});
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("Skipped IW8 1.20 zone \"%s\": %s", zone_name.data(), e.what());
				}
			}

			if (result.techsets.empty())
			{
				throw std::runtime_error(std::format("{} has no IW8 1.20 techsets, set -target_path", target_folder().string()));
			}

			return result;
		}

		const catalog& get_catalog()
		{
			if (target_catalog)
			{
				return *target_catalog;
			}

			auto previous_files = game_files::exchange(open_target_files());
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

			const auto zones = list_techset_zones();
			if (zones.empty())
			{
				throw std::runtime_error(std::format("{} has no IW8 1.20 techsets zones, set -target_path", target_folder().string()));
			}

			const auto signature = catalog_signature(zones);
			target_catalog = read_catalog_cache(signature);
			if (!target_catalog)
			{
				target_catalog = scan_catalog(zones);
				write_catalog_cache(signature, *target_catalog);
			}

			for (const auto& name : target_catalog->techsets | std::views::keys)
			{
				if (const auto parsed = parse_name(name))
				{
					target_catalog->by_prefix[parsed->prefix].emplace_back(name);
				}
			}

			for (auto& names : target_catalog->by_prefix | std::views::values)
			{
				std::ranges::sort(names);
			}

			return *target_catalog;
		}

		std::unordered_set<std::uint16_t> get_texture_indices(const Material* material)
		{
			std::unordered_set<std::uint16_t> indices;
			for (auto i = 0; material->textureTable && i < material->textureCount; i++)
			{
				indices.insert(material->textureTable[i].index);
			}

			return indices;
		}

		std::unordered_set<std::uint16_t> get_constant_indices(const Material* material)
		{
			std::unordered_set<std::uint16_t> indices;
			for (auto i = 0; material->constantTable && i < material->constantCount; i++)
			{
				indices.insert(material->constantTable[i].index);
			}

			return indices;
		}

		bool has_textures(const target_techset& techset, const std::unordered_set<std::uint16_t>& textures)
		{
			return std::ranges::all_of(techset.textures, [&](const std::uint16_t index) { return textures.contains(index); });
		}

		std::string tail_token(const techset_name& name, const std::size_t index)
		{
			return index < name.tail.size() ? name.tail[index] : "";
		}

		std::size_t tail_distance(const techset_name& a, const techset_name& b)
		{
			if (a.tail == b.tail)
			{
				return 0;
			}

			std::size_t mismatches{};
			for (std::size_t i = 0; i < std::min(a.tail.size(), b.tail.size()); i++)
			{
				mismatches += a.tail[i] != b.tail[i];
			}

			const auto length = a.tail.size() > b.tail.size() ? a.tail.size() - b.tail.size() : b.tail.size() - a.tail.size();
			return 10 + length * 5 + mismatches;
		}

		std::optional<std::string> find_closest(const std::string& name, const Material* material)
		{
			const auto source = parse_name(name);
			if (!source)
			{
				return {};
			}

			const auto& techsets = get_catalog();
			const auto textures = get_texture_indices(material);
			const auto constants = get_constant_indices(material);

			using score = std::tuple<std::size_t, std::size_t, std::size_t, std::size_t, std::size_t, std::size_t, std::size_t, std::size_t, std::string>;
			std::optional<score> best;
			auto allow_missing_textures = false;
			const auto consider = [&](const std::string& candidate_name)
			{
				const auto& candidate = techsets.techsets.at(candidate_name);
				const auto other = parse_name(candidate_name);
				const auto missing_textures = std::ranges::count_if(candidate.textures, [&](const std::uint16_t index) { return !textures.contains(index); });
				if (!other || (missing_textures && !allow_missing_textures))
				{
					return;
				}

				const auto missing_constants = std::ranges::count_if(candidate.constants, [&](const std::uint16_t index) { return !constants.contains(index); });
				const auto drops_clutter_tint = textures.contains(144) &&
					std::ranges::find(candidate.textures, std::uint16_t{144}) == candidate.textures.end();
				const auto cull_mismatch = ((source->masks[0] ^ other->masks[0]) & 0x8000ull) != 0;
				const score value
				{
					static_cast<std::size_t>(missing_textures),
					static_cast<std::size_t>(drops_clutter_tint ? 1 : 0),
					static_cast<std::size_t>(cull_mismatch ? 1 : 0),
					static_cast<std::size_t>(tail_token(*source, 1) == tail_token(*other, 1) ? 0 : 100),
					tail_distance(*source, *other),
					static_cast<std::size_t>(std::popcount(source->masks[0] ^ other->masks[0]) + std::popcount(source->masks[1] ^ other->masks[1])),
					static_cast<std::size_t>(missing_constants),
					static_cast<std::size_t>(is_resident_zone(candidate.zone) ? 0 : 1),
					candidate_name,
				};

				if (!best || value < *best)
				{
					best = value;
				}
			};

			const auto search = [&]
			{
				if (const auto candidates = techsets.by_prefix.find(source->prefix); candidates != techsets.by_prefix.end())
				{
					std::ranges::for_each(candidates->second, consider);
				}

				if (!best)
				{
					const auto folder = name.substr(0, name.find('/') + 1);
					for (const auto& [prefix, candidates] : techsets.by_prefix)
					{
						if (prefix.substr(0, prefix.find('/') + 1) == folder)
						{
							std::ranges::for_each(candidates, consider);
						}
					}
				}
			};

			search();
			if (!best)
			{
				allow_missing_textures = true;
				search();
			}

			if (!best)
			{
				return {};
			}

			if (std::get<0>(*best))
			{
				ZONETOOL_WARNING("Material \"%s\": techset \"%s\" reads %zu textures that the material does not have", material->name, std::get<8>(*best).data(), std::get<0>(*best));
			}

			return std::get<8>(*best);
		}

		bool is_usable(const std::string& name, const std::unordered_set<std::uint16_t>& textures)
		{
			const auto& techsets = get_catalog().techsets;
			const auto entry = techsets.find(name);
			return entry != techsets.end() && has_textures(entry->second, textures);
		}
	}

	void load_catalog()
	{
		get_catalog();
	}

	std::optional<mapping> map(const Material* material)
	{
		if (!material->techniqueSet || !material->techniqueSet->name)
		{
			return {};
		}

		const std::string name = material->techniqueSet->name;
		const auto textures = get_texture_indices(material);
		if (is_usable(name, textures))
		{
			return mapping{name, match::exact};
		}

		const auto stripped = clear_164_mask_bits(name);
		if (stripped && is_usable(*stripped, textures))
		{
			return mapping{*stripped, match::stripped};
		}

		if (auto closest = find_closest(stripped.value_or(name), material))
		{
			return mapping{std::move(*closest), match::closest};
		}

		return {};
	}

	std::vector<std::uint16_t> required_textures(const std::string& name)
	{
		const auto& techsets = get_catalog().techsets;
		const auto entry = techsets.find(name);
		return entry != techsets.end() ? entry->second.textures : std::vector<std::uint16_t>{};
	}

	void use(const std::string& name, const bool needs_file)
	{
		used_techsets[name] |= needs_file;
	}

	void dump_used()
	{
		const auto used = std::exchange(used_techsets, {});
		if (used.empty())
		{
			return;
		}

		const auto& techsets = get_catalog();
		std::map<std::string, std::set<std::string>> techset_zones;
		std::unordered_set<std::string> owned;
		for (const auto& [name, needs_file] : used)
		{
			const auto& entry = techsets.techsets.at(name);
			const auto resident = is_resident_zone(entry.zone);
			add_csv_row("techset", resident ? ","s + name : name);
			if (!resident)
			{
				owned.insert(name);
			}

			if (!resident || needs_file)
			{
				techset_zones[entry.zone].insert(name);
			}
		}

		if (techset_zones.empty())
		{
			return;
		}

		auto previous_files = game_files::exchange(open_target_files());
		const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

		std::map<std::string, std::unordered_set<std::string>> shader_zones;
		const auto add_shader = [&](const XAssetType type, const char* name)
		{
			const auto key = shader_key(type, name);
			const auto owner = techsets.shaders.find(key);
			if (owner == techsets.shaders.end())
			{
				ZONETOOL_WARNING("IW8 1.20 %s \"%s\" is in no techsets zone", type_to_string(type), name);
				add_csv_row(type_to_string(type), ","s + name);
			}
			else if (is_resident_zone(owner->second))
			{
				add_csv_row(type_to_string(type), ","s + name);
			}
			else
			{
				shader_zones[owner->second].insert(key);
			}
		};

		const auto dump_shaders = [&](const loaded_zone& zone, const std::string& zone_name)
		{
			const auto keys = shader_zones.find(zone_name);
			if (keys == shader_zones.end())
			{
				return;
			}

			for (const auto& asset : zone.assets)
			{
				if (asset.referenced || !is_shader_type(asset.type))
				{
					continue;
				}

				const auto* name = get_asset_name(asset.type, asset.header);
				if (keys->second.contains(shader_key(asset.type, name)))
				{
					zonetool::iw8::dump_asset(asset.type, asset.header);
					add_csv_row(type_to_string(asset.type), name);
				}
			}

			shader_zones.erase(keys);
		};

		for (const auto& [zone_name, names] : techset_zones)
		{
			with_target_zone(zone_name, [&](const loaded_zone& zone)
			{
				for (const auto& asset : zone.assets)
				{
					auto* techset = static_cast<MaterialTechniqueSet*>(asset.header);
					if (asset.referenced || asset.type != ASSET_TYPE_TECHNIQUE_SET || !names.contains(techset->name))
					{
						continue;
					}

					zonetool::iw8::technique_set::dump(techset);
					if (!owned.contains(techset->name))
					{
						continue;
					}

					for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
					{
						const auto* technique = techset->maskedTechniques[i];
						if (!technique)
						{
							continue;
						}

						if (technique->vertexShader)
						{
							add_shader(ASSET_TYPE_VERTEXSHADER, technique->vertexShader->name);
						}

						if (technique->hullShader)
						{
							add_shader(ASSET_TYPE_HULLSHADER, technique->hullShader->name);
						}

						if (technique->domainShader)
						{
							add_shader(ASSET_TYPE_DOMAINSHADER, technique->domainShader->name);
						}

						if (technique->pixelShader)
						{
							add_shader(ASSET_TYPE_PIXELSHADER, technique->pixelShader->name);
						}
					}
				}

				dump_shaders(zone, zone_name);
			});
		}

		while (!shader_zones.empty())
		{
			const auto zone_name = shader_zones.begin()->first;
			with_target_zone(zone_name, [&](const loaded_zone& zone)
			{
				dump_shaders(zone, zone_name);
			});
			shader_zones.erase(zone_name);
		}
	}
}
