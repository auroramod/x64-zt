#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

namespace zonetool::convert::s1_s2
{
	namespace
	{
		namespace source = zonetool::s1;
		namespace target = zonetool::h1::converter::s2;

		utils::memory::allocator deferred_allocator;
		std::unordered_map<std::string, zonetool::h1::MaterialTechniqueSet*> converted_techsets;
		std::unordered_map<const source::Material*, zonetool::h1::Material*> converted_materials;
		std::unordered_set<const void*> converted_sounds;

		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		zonetool::h1::MaterialTechniqueSet* convert_techset(source::MaterialTechniqueSet* asset)
		{
			const auto [entry, inserted] = converted_techsets.try_emplace(asset->name);
			if (inserted)
			{
				auto* loaded = source::db_find_x_asset_header_safe(source::ASSET_TYPE_TECHNIQUE_SET, asset->name).techniqueSet;
				entry->second = zonetool::s1::converter::h1::techset::convert(loaded ? loaded : asset, deferred_allocator);
				db_add_asset(zonetool::h1::ASSET_TYPE_TECHNIQUE_SET, entry->second->name, entry->second); // read by h1_s2
			}
			return entry->second;
		}

		zonetool::h1::Material* convert_material(source::Material* asset)
		{
			const auto [entry, inserted] = converted_materials.try_emplace(asset);
			if (inserted)
			{
				entry->second = zonetool::s1::converter::h1::material::convert(asset, deferred_allocator);
				if (asset->techniqueSet)
				{
					entry->second->techniqueSet = convert_techset(asset->techniqueSet);
				}
			}
			return entry->second;
		}

		void dump_xmodel(zonetool::h1::XModel* asset)
		{
			const auto model = deferred_allocator.allocate<zonetool::h1::XModel>();
			*model = *asset;
			if (asset->materialHandles)
			{
				model->materialHandles = deferred_allocator.allocate_array<zonetool::h1::Material*>(asset->numsurfs);
				for (auto i = 0; i < asset->numsurfs; i++)
				{
					if (asset->materialHandles[i])
					{
						model->materialHandles[i] = convert_material(reinterpret_cast<source::Material*>(asset->materialHandles[i]));
					}
				}
			}
			target::xmodel::dump(model);
		}

		void convert_sounds()
		{
			std::vector<source::snd_alias_list_t*> sounds;
			db_enum_assets(source::ASSET_TYPE_SOUND, [&](void* header)
			{
				if (!converted_sounds.contains(header))
				{
					sounds.emplace_back(header_as<source::snd_alias_list_t>(header));
				}
			});

			for (const auto sound : sounds)
			{
				const auto converted = zonetool::s1::converter::h1::sound::convert(sound, deferred_allocator, false);
				db_add_asset(zonetool::h1::ASSET_TYPE_SOUND, converted->name, converted); // read by h1_s2
				converted_sounds.emplace(converted);
			}
		}

		bool is_unnamed_key_line(const std::string& line)
		{
			return !line.empty() && std::isdigit(static_cast<unsigned char>(line.front())) && !line.starts_with("0 ");
		}

		void remove_unnamed_keys(zonetool::h1::MapEnts* asset, utils::memory::allocator& allocator)
		{
			std::string buffer;
			for (const auto& line : utils::string::split(std::string{asset->entityString, static_cast<std::size_t>(asset->numEntityChars)}, '\n'))
			{
				if (is_unnamed_key_line(line))
				{
					ZONETOOL_WARNING("map_ents: S1 key id \"%s\" has no name, dropping it", line.data());
					continue;
				}

				buffer.append(line).append("\n");
			}

			asset->entityString = allocator.duplicate_string(buffer);
			asset->numEntityChars = static_cast<int>(buffer.size());
		}

		void dump_mapents(source::MapEnts* asset)
		{
			utils::memory::allocator allocator;
			const auto h1_asset = zonetool::s1::converter::h1::mapents::convert(asset, allocator);
			remove_unnamed_keys(h1_asset, allocator);
			target::mapents::dump(h1_asset);
		}

		void dump_gfxworld(source::GfxWorld* asset)
		{
			const auto world = zonetool::s1::converter::h1::gfxworld::convert(asset, deferred_allocator);
			for (auto i = 0u; i < asset->surfaceCount; i++)
			{
				if (const auto material = asset->dpvs.surfaces[i].material)
				{
					world->dpvs.surfaces[i].material = convert_material(material);
				}
			}
			target::gfxworld::dump(world);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			switch (type)
			{
			case source::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<zonetool::h1::GfxImage>(header));
				break;
			case source::ASSET_TYPE_MATERIAL:
				target::material::dump(convert_material(header_as<source::Material>(header)));
				break;
			case source::ASSET_TYPE_XMODEL:
				dump_xmodel(header_as<zonetool::h1::XModel>(header));
				break;
			case source::ASSET_TYPE_XMODEL_SURFS:
				target::xsurface::dump(header_as<zonetool::h1::XModelSurfs>(header));
				break;
			case source::ASSET_TYPE_CLIPMAP:
				convert_sounds();
				target::clipmap::dump(header_as<zonetool::h1::clipMap_t>(header));
				break;
			case source::ASSET_TYPE_COMWORLD:
				target::comworld::dump(header_as<zonetool::h1::ComWorld>(header));
				break;
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(header_as<zonetool::h1::FxWorld>(header));
				break;
			case source::ASSET_TYPE_GFXWORLD:
				dump_gfxworld(header_as<source::GfxWorld>(header));
				break;
			case source::ASSET_TYPE_GLASSWORLD:
				target::glassworld::dump(header_as<zonetool::h1::GlassWorld>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS:
				convert_sounds();
				dump_mapents(header_as<source::MapEnts>(header));
				break;
			case source::ASSET_TYPE_PHYSWORLDMAP:
				target::physworld::dump(header_as<zonetool::h1::PhysWorld>(header));
				break;
			default:
				break;
			}
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			target::set_s2_folder(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			target::finish(zone_name);
			for (const auto& [name, techset] : converted_techsets)
			{
				db_remove_asset(zonetool::h1::ASSET_TYPE_TECHNIQUE_SET, techset->name);
			}
			std::vector<std::string> sound_names;
			db_enum_assets(zonetool::h1::ASSET_TYPE_SOUND, [&](void* header)
			{
				if (converted_sounds.contains(header))
				{
					sound_names.emplace_back(header_as<zonetool::h1::snd_alias_list_t>(header)->name);
				}
			});
			for (const auto& name : sound_names)
			{
				db_remove_asset(zonetool::h1::ASSET_TYPE_SOUND, name);
			}
			converted_sounds.clear();
			converted_techsets.clear();
			converted_materials.clear();
			deferred_allocator.clear();
		}
	}

	const converter& definition()
	{
		static const converter s1_s2
		{
			.source = "s1",
			.target = "s2",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
		};

		return s1_s2;
	}
}
