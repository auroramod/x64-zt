#include <std_include.hpp>
#include "../include.hpp"
#include "techset.hpp"

#include <h1/zone/loader.hpp>

#include <io/game_files.hpp>
#include <utils/io.hpp>
#include <utils/string.hpp>

namespace zonetool::iw5::converter::h1
{
	namespace techset
	{
		namespace
		{
			namespace target = zonetool::h1;

			std::filesystem::path h1_folder;
			std::optional<stock_catalog> h1_catalog;
			std::map<std::string, used_material> used_materials;

			bool is_resident_zone(const std::string& zone)
			{
				static const std::unordered_set<std::string> zones
				{
					"code_post_gfx_mp",
					"techsets_common_core_mp",
					"techsets_common_mp",
					"techsets_ui_mp",
				};

				return zones.contains(zone);
			}

			bool is_shader_type(const std::int32_t type)
			{
				return type == target::ASSET_TYPE_VERTEXSHADER || type == target::ASSET_TYPE_HULLSHADER
					|| type == target::ASSET_TYPE_DOMAINSHADER || type == target::ASSET_TYPE_PIXELSHADER;
			}

			std::string shader_key(const std::int32_t type, const std::string& name)
			{
				return std::format("{}\t{}", type, name);
			}

			std::unique_ptr<game_files::source> open_h1_files()
			{
				if (h1_folder.empty())
				{
					throw std::runtime_error("H1 game folder is not set, set -target_path");
				}

				return game_files::open_folder(h1_folder / "zone");
			}

			template <typename Callback>
			void with_h1_zone(const std::string& zone_name, Callback&& callback)
			{
				const auto path = game_files::find_zone(zone_name);
				if (!path)
				{
					ZONETOOL_WARNING("H1 zone \"%s\" is missing", zone_name.data());
					return;
				}

				const auto database = db_create();
				db_scope scope(*database);
				const auto zone = target::load_zone(*path);
				callback(*zone);
			}

			std::uint16_t normalize_blend(const std::uint32_t blend)
			{
				return (blend & target::GFXS3_BLENDOP_RGB_MASK) ? static_cast<std::uint16_t>(blend & target::GFXS3_BLEND_RGB_MASK) : 0;
			}

			std::vector<std::uint16_t> normalize_blends(const std::vector<std::uint16_t>& blends)
			{
				std::set<std::uint16_t> result;
				for (const auto blend : blends)
				{
					result.insert(normalize_blend(blend));
				}

				return {result.begin(), result.end()};
			}

			std::vector<std::uint16_t> material_blends(const target::Material* material)
			{
				std::set<std::uint16_t> blends;
				for (auto i = 0; material->stateBitsTable && i < material->stateBitsCount; i++)
				{
					blends.insert(normalize_blend(material->stateBitsTable[i].loadBits[3]));
				}

				return {blends.begin(), blends.end()};
			}

			std::vector<std::uint16_t> techset_techniques(const target::MaterialTechniqueSet* techset)
			{
				std::vector<std::uint16_t> techniques;
				for (auto i = 0; i < target::TECHNIQUE_COUNT; i++)
				{
					if (techset->techniques[i])
					{
						techniques.emplace_back(static_cast<std::uint16_t>(i));
					}
				}

				return techniques;
			}

			std::vector<std::uint16_t> material_techniques(const target::Material* material)
			{
				std::vector<std::uint16_t> techniques;
				for (auto i = 0; i < target::TECHNIQUE_COUNT; i++)
				{
					if (material->stateBitsEntry[i] != 0xFF)
					{
						techniques.emplace_back(static_cast<std::uint16_t>(i));
					}
				}

				return techniques;
			}

			void add_techset(stock_catalog& result, const target::MaterialTechniqueSet* techset, const std::string& zone)
			{
				const auto [entry, inserted] = result.techsets.try_emplace(techset->name);
				if (inserted || (is_resident_zone(zone) && !is_resident_zone(entry->second.zone)))
				{
					entry->second = stock_techset{zone, techset_techniques(techset)};
				}
			}

			void add_entry(std::unordered_map<std::string, std::string>& entries, const std::string& key, const std::string& zone)
			{
				const auto [entry, inserted] = entries.try_emplace(key, zone);
				if (!inserted && is_resident_zone(zone) && !is_resident_zone(entry->second))
				{
					entry->second = zone;
				}
			}

			void add_material(stock_catalog& result, const target::Material* material, const std::string& zone)
			{
				if (!material->techniqueSet || !material->techniqueSet->name)
				{
					return;
				}

				auto& candidates = result.materials[material->techniqueSet->name];
				auto blends = material_blends(material);
				auto techniques = material_techniques(material);
				if (std::ranges::any_of(candidates, [&](const stock_material& candidate)
				{
					return candidate.blends == blends && candidate.techniques == techniques;
				}))
				{
					return;
				}

				candidates.emplace_back(zone, material->name, std::move(blends), std::move(techniques));
			}

			std::vector<std::string> list_techset_zones()
			{
				std::set<std::string> zones;
				for (const auto& path : game_files::list_zones())
				{
					const auto name = path.stem().string();
					if (name.starts_with("techsets_") || name == "code_post_gfx_mp")
					{
						zones.insert(name);
					}
				}

				return {zones.begin(), zones.end()};
			}

			std::string catalog_signature(const std::vector<std::string>& zones)
			{
				auto result = std::format("h1 techsets 4\nfolder {}\n", h1_folder.string());
				for (const auto& zone : zones)
				{
					result += std::format("zone {}\n", zone);
				}

				return result;
			}

			std::string join_indices(const std::vector<std::uint16_t>& blends)
			{
				std::string result;
				for (const auto blend : blends)
				{
					result += (result.empty() ? "" : ",") + std::to_string(blend);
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

			std::optional<stock_catalog> read_catalog_cache(const std::string& signature)
			{
				std::string data;
				if (!utils::io::read_file(filesystem::get_cache_path("h1_techsets.txt"), &data) || !data.starts_with(signature))
				{
					return {};
				}

				stock_catalog result;
				std::istringstream stream(data.substr(signature.size()));
				std::string line;
				while (std::getline(stream, line))
				{
					auto fields = utils::string::split(line, '\t');
					fields.resize(std::max<std::size_t>(fields.size(), 6));
					if (fields[0] == "t")
					{
						result.techsets.try_emplace(fields[2], stock_techset{fields[1], split_indices(fields[3])});
					}
					else if (fields[0] == "s")
					{
						result.shaders.try_emplace(shader_key(std::stoi(fields[2]), fields[3]), fields[1]);
					}
					else if (fields[0] == "m")
					{
						result.materials[fields[2]].emplace_back(fields[1], fields[3], split_indices(fields[4]), split_indices(fields[5]));
					}
				}

				return result;
			}

			void write_catalog_cache(const std::string& signature, const stock_catalog& result)
			{
				auto data = signature;
				for (const auto& [name, techset] : result.techsets)
				{
					data += std::format("t\t{}\t{}\t{}\n", techset.zone, name, join_indices(techset.techniques));
				}

				for (const auto& [key, zone] : result.shaders)
				{
					data += std::format("s\t{}\t{}\n", zone, key);
				}

				for (const auto& [techset, materials] : result.materials)
				{
					for (const auto& material : materials)
					{
						data += std::format("m\t{}\t{}\t{}\t{}\t{}\n", material.zone, techset, material.name, join_indices(material.blends),
							join_indices(material.techniques));
					}
				}

				utils::io::write_file(filesystem::get_cache_path("h1_techsets.txt"), data);
			}

			stock_catalog scan_catalog(const std::vector<std::string>& zones)
			{
				ZONETOOL_INFO("Reading H1 techsets from \"%s\"...", h1_folder.string().data());

				stock_catalog result;
				for (const auto& zone_name : zones)
				{
					try
					{
						with_h1_zone(zone_name, [&](const target::loaded_zone& zone)
						{
							for (const auto& asset : zone.assets)
							{
								if (asset.referenced)
								{
									continue;
								}

								if (asset.type == target::ASSET_TYPE_TECHNIQUE_SET)
								{
									add_techset(result, static_cast<const target::MaterialTechniqueSet*>(asset.header), zone_name);
								}
								else if (is_shader_type(asset.type))
								{
									add_entry(result.shaders, shader_key(asset.type, target::get_asset_name(asset.type, asset.header)), zone_name);
								}
								else if (asset.type == target::ASSET_TYPE_MATERIAL)
								{
									add_material(result, static_cast<const target::Material*>(asset.header), zone_name);
								}
							}
						});
					}
					catch (const std::exception& e)
					{
						ZONETOOL_WARNING("Skipped H1 zone \"%s\": %s", zone_name.data(), e.what());
					}
				}

				if (result.techsets.empty())
				{
					throw std::runtime_error(std::format("{} has no H1 techsets, set -target_path", h1_folder.string()));
				}

				return result;
			}

			const stock_catalog& get_catalog()
			{
				if (h1_catalog)
				{
					return *h1_catalog;
				}

				const auto zones = list_techset_zones();
				if (zones.empty())
				{
					throw std::runtime_error(std::format("{} has no H1 techsets zones, set -target_path", h1_folder.string()));
				}

				const auto signature = catalog_signature(zones);
				h1_catalog = read_catalog_cache(signature);
				if (!h1_catalog)
				{
					h1_catalog = scan_catalog(zones);
					write_catalog_cache(signature, *h1_catalog);
				}

				return *h1_catalog;
			}

			bool contains_all(const std::vector<std::uint16_t>& values, const std::vector<std::uint16_t>& required)
			{
				return std::ranges::all_of(required, [&](const std::uint16_t value) { return std::ranges::find(values, value) != values.end(); });
			}

			const stock_material* choose_stock_material(const std::vector<stock_material>& candidates, const std::string& techset_name,
				const stock_techset& techset, const std::vector<std::uint16_t>& blends, const std::string& material)
			{
				std::vector<const stock_material*> covering;
				for (const auto& candidate : candidates)
				{
					if (contains_all(candidate.techniques, techset.techniques))
					{
						covering.emplace_back(&candidate);
					}
				}

				if (covering.empty())
				{
					ZONETOOL_WARNING("No stock H1 material has state for every technique of techset \"%s\" (material \"%s\")",
						techset_name.data(), material.data());
					return nullptr;
				}

				for (const auto* candidate : covering)
				{
					if (candidate->blends == blends)
					{
						return candidate;
					}
				}

				for (const auto* candidate : covering)
				{
					if (contains_all(candidate->blends, blends))
					{
						return candidate;
					}
				}

				ZONETOOL_WARNING("No stock H1 material matches the blend of material \"%s\", using the state of \"%s\"", material.data(),
					covering.front()->name.data());
				return covering.front();
			}

			void add_shader(const stock_catalog& techsets, std::map<std::string, std::set<std::string>>& shader_zones, const std::int32_t type, const char* name)
			{
				const auto key = shader_key(type, name);
				const auto owner = techsets.shaders.find(key);
				if (owner == techsets.shaders.end())
				{
					ZONETOOL_WARNING("H1 shader \"%s\" is in no techsets zone", name);
				}
				else if (!is_resident_zone(owner->second))
				{
					shader_zones[owner->second].insert(key);
				}
			}

			void add_technique_shaders(const stock_catalog& techsets, std::map<std::string, std::set<std::string>>& shader_zones, const target::MaterialTechniqueSet* asset)
			{
				for (const auto* technique : asset->techniques)
				{
					for (auto i = 0; technique && i < technique->hdr.passCount; i++)
					{
						const auto& pass = technique->passArray[i];
						if (pass.vertexShader)
						{
							add_shader(techsets, shader_zones, target::ASSET_TYPE_VERTEXSHADER, pass.vertexShader->name);
						}
						if (pass.hullShader)
						{
							add_shader(techsets, shader_zones, target::ASSET_TYPE_HULLSHADER, pass.hullShader->name);
						}
						if (pass.domainShader)
						{
							add_shader(techsets, shader_zones, target::ASSET_TYPE_DOMAINSHADER, pass.domainShader->name);
						}
						if (pass.pixelShader)
						{
							add_shader(techsets, shader_zones, target::ASSET_TYPE_PIXELSHADER, pass.pixelShader->name);
						}
					}
				}
			}

			void dump_shader(const std::int32_t type, void* header)
			{
				switch (type)
				{
				case target::ASSET_TYPE_VERTEXSHADER:
					target::vertex_shader::dump(static_cast<target::MaterialVertexShader*>(header));
					break;
				case target::ASSET_TYPE_HULLSHADER:
					target::hull_shader::dump(static_cast<target::MaterialHullShader*>(header));
					break;
				case target::ASSET_TYPE_DOMAINSHADER:
					target::domain_shader::dump(static_cast<target::MaterialDomainShader*>(header));
					break;
				case target::ASSET_TYPE_PIXELSHADER:
					target::pixel_shader::dump(static_cast<target::MaterialPixelShader*>(header));
					break;
				default:
					break;
				}
			}

			void dump_material_state(const material_state& state, target::Material* stock)
			{
				target::techset::dump_statebits(state.techset, state.material, stock->stateBitsEntry);
				target::techset::dump_statebits_map(state.techset, state.material, stock->stateBitsTable, stock->stateBitsCount);
				target::techset::dump_constant_buffer_indexes(state.techset, state.material, stock->constantBufferIndex);
				target::techset::dump_constant_buffer_def_array(state.techset, state.material, stock->constantBufferCount, stock->constantBufferTable);
			}
		}

		void set_h1_folder(const std::filesystem::path& folder)
		{
			h1_folder = folder;
		}

		void use(const std::string& techset, const std::string& material, const std::vector<std::uint16_t>& source_blends)
		{
			used_materials.insert_or_assign(material, used_material{techset, normalize_blends(source_blends)});
		}

		void dump_used()
		{
			const auto used = std::exchange(used_materials, {});
			if (used.empty())
			{
				return;
			}

			auto previous_files = game_files::exchange(open_h1_files());
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

			const auto& techsets = get_catalog();
			std::map<std::string, std::set<std::string>> techset_zones;
			std::map<std::string, std::vector<material_state>> state_zones;
			for (const auto& [material, entry] : used)
			{
				const auto owner = techsets.techsets.find(entry.techset);
				if (owner == techsets.techsets.end())
				{
					ZONETOOL_WARNING("H1 techset \"%s\" of material \"%s\" is in no techsets zone", entry.techset.data(), material.data());
					continue;
				}

				if (!is_resident_zone(owner->second.zone))
				{
					techset_zones[owner->second.zone].insert(entry.techset);
				}

				const auto candidates = techsets.materials.find(entry.techset);
				if (candidates == techsets.materials.end() || candidates->second.empty())
				{
					ZONETOOL_WARNING("H1 techset \"%s\" of material \"%s\" has no stock material", entry.techset.data(), material.data());
					continue;
				}

				const auto* stock = choose_stock_material(candidates->second, entry.techset, owner->second, entry.blends, material);
				if (stock)
				{
					state_zones[stock->zone].emplace_back(entry.techset, material, stock->name);
				}
			}

			std::set<std::string> zones;
			for (const auto& zone : techset_zones | std::views::keys)
			{
				zones.insert(zone);
			}
			for (const auto& zone : state_zones | std::views::keys)
			{
				zones.insert(zone);
			}

			std::map<std::string, std::set<std::string>> shader_zones;
			for (const auto& zone_name : zones)
			{
				with_h1_zone(zone_name, [&](const target::loaded_zone& zone)
				{
					const auto& dump_techsets = techset_zones[zone_name];
					std::unordered_map<std::string, target::Material*> materials;
					for (const auto& asset : zone.assets)
					{
						if (asset.referenced)
						{
							continue;
						}

						if (asset.type == target::ASSET_TYPE_MATERIAL)
						{
							const auto material = static_cast<target::Material*>(asset.header);
							materials.try_emplace(material->name, material);
						}
						else if (asset.type == target::ASSET_TYPE_TECHNIQUE_SET)
						{
							const auto techset = static_cast<target::MaterialTechniqueSet*>(asset.header);
							if (dump_techsets.contains(techset->name))
							{
								target::techset::dump(techset);
								add_technique_shaders(techsets, shader_zones, techset);
							}
						}
					}

					for (const auto& state : state_zones[zone_name])
					{
						const auto stock = materials.find(state.stock_material);
						if (stock == materials.end())
						{
							ZONETOOL_WARNING("H1 material \"%s\" is missing in zone \"%s\"", state.stock_material.data(), zone_name.data());
							continue;
						}

						dump_material_state(state, stock->second);
					}
				});
			}

			for (const auto& [zone_name, keys] : shader_zones)
			{
				with_h1_zone(zone_name, [&](const target::loaded_zone& zone)
				{
					for (const auto& asset : zone.assets)
					{
						if (!asset.referenced && is_shader_type(asset.type)
							&& keys.contains(shader_key(asset.type, target::get_asset_name(asset.type, asset.header))))
						{
							dump_shader(asset.type, asset.header);
						}
					}
				});
			}
		}
	}
}
