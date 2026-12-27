#include <std_include.hpp>
#include "converter.hpp"
#include "assets/destructibles.hpp"

#include <game.hpp>
#include <zone/final_target.hpp>

#include <iw3_iw4/assets/clipmap.hpp>
#include <iw3_iw4/assets/comworld.hpp>
#include <iw3_iw4/assets/fx.hpp>
#include <iw3_iw4/assets/game_world.hpp>
#include <iw3_iw4/assets/gfx_image.hpp>
#include <iw3_iw4/assets/gfxlightdef.hpp>
#include <iw3_iw4/assets/gfxworld.hpp>
#include <iw3_iw4/assets/loadedsound.hpp>
#include <iw3_iw4/assets/mapents.hpp>
#include <iw3_iw4/assets/material.hpp>
#include <iw3_iw4/assets/physpreset.hpp>
#include <iw3_iw4/assets/sound.hpp>
#include <iw3_iw4/assets/soundcurve.hpp>
#include <iw3_iw4/assets/techset.hpp>
#include <iw3_iw4/assets/xanim_parts.hpp>
#include <iw3_iw4/assets/xmodel.hpp>
#include <iw4_iw5/assets/clipmap.hpp>
#include <iw4_iw5/assets/comworld.hpp>
#include <iw4_iw5/assets/fx.hpp>
#include <iw4_iw5/assets/fxworld.hpp>
#include <iw4_iw5/assets/game_world.hpp>
#include <iw4_iw5/assets/gfx_image.hpp>
#include <iw4_iw5/assets/gfxlightdef.hpp>
#include <iw4_iw5/assets/gfxworld.hpp>
#include <iw4_iw5/assets/mapents.hpp>
#include <iw4_iw5/assets/material.hpp>
#include <iw4_iw5/assets/physpreset.hpp>
#include <iw4_iw5/assets/sound.hpp>
#include <iw4_iw5/assets/techset.hpp>
#include <iw4_iw5/assets/xanim_parts.hpp>
#include <iw4_iw5/assets/xmodel.hpp>
#include <iw5_iw6/assets/clipmap.hpp>
#include <iw5_iw6/assets/comworld.hpp>
#include <iw5_iw6/assets/fxeffectdef.hpp>
#include <iw5_iw6/assets/fxworld.hpp>
#include <iw5_iw6/assets/gfximage.hpp>
#include <iw5_iw6/assets/gfxlightdef.hpp>
#include <iw5_iw6/assets/gfxworld.hpp>
#include <iw5_iw6/assets/glassworld.hpp>
#include <iw5_iw6/assets/level.hpp>
#include <iw5_iw6/assets/loadedsound.hpp>
#include <iw5_iw6/assets/mapents.hpp>
#include <iw5_iw6/assets/material.hpp>
#include <iw5_iw6/assets/physcollmap.hpp>
#include <iw5_iw6/assets/physpreset.hpp>
#include <iw5_iw6/assets/script.hpp>
#include <iw5_iw6/assets/sound.hpp>
#include <iw5_iw6/assets/soundcurve.hpp>
#include <iw5_iw6/assets/xanim.hpp>
#include <iw5_iw6/assets/xmodel.hpp>
#include <iw5_iw6/assets/xsurface.hpp>

#include <utils/string.hpp>

namespace zonetool::convert::iw3_iw6
{
	const converter& definition();

	namespace
	{
		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		template <typename S>
		S* find_as(const std::int32_t type, const char* name)
		{
			return header_as<S>(db_find_asset(type, name));
		}

		void dump_model(zonetool::iw5::XModel* model)
		{
			namespace target = zonetool::iw5::converter::iw6;

			for (auto i = 0; i < model->numLods; i++)
			{
				const auto surfaces = model->lodInfo[i].modelSurfs.get();
				if (surfaces)
				{
					target::xsurface::dump(surfaces);
				}
			}

			if (const auto collmap = model->physCollmap.get())
			{
				target::physcollmap::dump(collmap);
			}

			target::xmodel::dump(model);
		}

		std::string get_rawfile_text(zonetool::iw3::RawFile* asset)
		{
			return asset && asset->buffer ? std::string(asset->buffer.get(), asset->len) : std::string();
		}

		std::string find_rawfile_text(const std::string& name)
		{
			return get_rawfile_text(static_cast<zonetool::iw3::RawFile*>(db_find_asset(zonetool::iw3::ASSET_TYPE_RAWFILE, name)));
		}

		zonetool::iw5::ComWorld* convert_com_world(zonetool::iw3::ComWorld* asset, x86::allocator& allocator)
		{
			const auto iw4_asset = zonetool::iw3::converter::iw4::comworld::convert(asset, allocator);
			if (const auto world = find_as<zonetool::iw3::GfxWorld>(zonetool::iw3::ASSET_TYPE_GFXWORLD, asset->name.get()))
			{
				zonetool::iw3::converter::iw4::comworld::set_sun_color(iw4_asset, world);
			}

			return zonetool::iw4::converter::iw5::comworld::convert(iw4_asset, allocator);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw3;
			namespace stage = zonetool::iw4::converter::iw5;
			namespace target = zonetool::iw5::converter::iw6;

			x86::allocator allocator;
			target::set_source_game(target::source_game::iw3);

			switch (type)
			{
			case source::ASSET_TYPE_XANIMPARTS:
			{
				const auto iw4_asset = source::converter::iw4::xanim_parts::convert(header_as<source::XAnimParts>(header), allocator);
				target::xanim::dump(stage::xanim_parts::convert(iw4_asset));
				break;
			}
			case source::ASSET_TYPE_XMODEL:
			{
				const auto iw4_asset = source::converter::iw4::xmodel::convert(header_as<source::XModel>(header), allocator);
				dump_model(stage::xmodel::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_MATERIAL:
			{
				const auto material = header_as<source::Material>(header);
				remap_shadow_techset(material->techniqueSet.get(), &source::MaterialTechniqueSet::remappedTechniqueSet, source::ASSET_TYPE_TECHNIQUE_SET);
				const auto iw4_asset = source::converter::iw4::material::convert(material, allocator);
				const auto iw5_asset = stage::material::convert(iw4_asset, allocator);
				if (is_sun_sprite<source::GfxWorld>(material, source::ASSET_TYPE_GFXWORLD))
				{
					stage::material::set_depth_test(iw5_asset); // iw5 depth tests the sun
				}

				target::material::dump(iw5_asset);
				break;
			}
			case source::ASSET_TYPE_IMAGE:
			{
				const auto iw4_asset = source::converter::iw4::gfx_image::convert(header_as<source::GfxImage>(header), allocator);
				target::gfximage::dump(stage::gfx_image::convert(iw4_asset));
				break;
			}
			case source::ASSET_TYPE_COMWORLD:
			{
				target::comworld::dump(convert_com_world(header_as<source::ComWorld>(header), allocator));
				break;
			}
			case source::ASSET_TYPE_CLIPMAP:
			case source::ASSET_TYPE_CLIPMAP_PVS:
			{
				const auto iw4_asset = source::converter::iw4::clipmap::convert(header_as<source::clipMap_t>(header), allocator);
				target::clipmap::dump(stage::clipmap::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_MAP_ENTS:
			{
				const auto map_ents = header_as<source::MapEnts>(header);
				const auto clip_map = find_as<source::clipMap_t>(source::ASSET_TYPE_CLIPMAP_PVS, map_ents->name.get());
				const auto iw4_asset = source::converter::iw4::mapents::convert(map_ents, clip_map, allocator);
				target::mapents::dump(stage::mapents::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_GFXWORLD:
			{
				const auto world = header_as<source::GfxWorld>(header);
				const auto iw4_asset = source::converter::iw4::gfxworld::convert(world, allocator);
				const auto clip_map = find_as<source::clipMap_t>(source::ASSET_TYPE_CLIPMAP_PVS, world->name.get());
				const auto com_world = find_as<source::ComWorld>(source::ASSET_TYPE_COMWORLD, world->name.get());
				target::gfxworld::dump(stage::gfxworld::convert(iw4_asset, allocator),
					clip_map ? stage::clipmap::convert(source::converter::iw4::clipmap::convert(clip_map, allocator), allocator) : nullptr,
					com_world ? convert_com_world(com_world, allocator) : nullptr);
				break;
			}
			case source::ASSET_TYPE_FX:
			{
				const auto iw4_asset = source::converter::iw4::fx::convert(header_as<source::FxEffectDef>(header), allocator);
				target::fxeffectdef::dump(stage::fx::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_PHYSPRESET:
			{
				const auto iw4_asset = source::converter::iw4::physpreset::convert(header_as<source::PhysPreset>(header), allocator);
				target::physpreset::dump(stage::physpreset::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_SOUND:
			{
				const auto iw4_asset = source::converter::iw4::sound::convert(header_as<source::snd_alias_list_t>(header), allocator);
				target::sound::dump(stage::sound::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_SOUND_CURVE:
			{
				const auto iw4_asset = source::converter::iw4::soundcurve::convert(header_as<source::SndCurve>(header), allocator);
				target::soundcurve::dump(stage::sound::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_LOADED_SOUND:
			{
				const auto iw4_asset = source::converter::iw4::loadedsound::convert(header_as<source::LoadedSound>(header), allocator);
				target::loadedsound::dump(stage::sound::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_LIGHT_DEF:
			{
				const auto iw4_asset = source::converter::iw4::gfxlightdef::convert(header_as<source::GfxLightDef>(header), allocator);
				target::gfxlightdef::dump(stage::gfxlightdef::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_GAMEWORLD_MP:
			{
				const auto asset = header_as<source::GameWorldMp>(header);
				const auto iw4_asset = source::converter::iw4::game_world::convert(asset, allocator);
				target::glassworld::dump(stage::game_world::convert(iw4_asset, allocator));

				const auto iw4_fx_world = source::converter::iw4::game_world::convert_fx_world(asset, allocator);
				target::fxworld::dump(stage::fxworld::convert(iw4_fx_world, allocator));
				break;
			}
			case source::ASSET_TYPE_RAWFILE:
			{
				const auto asset = header_as<source::RawFile>(header);
				if (!target::level::collect_rawfile(asset->name.get(), get_rawfile_text(asset)))
				{
					source::rawfile::dump(asset);
				}
				break;
			}
			case source::ASSET_TYPE_STRINGTABLE:
				source::string_table::dump(header_as<source::StringTable>(header));
				break;
			default:
				break;
			}
		}

		std::vector<std::string> required_zones(const std::string&)
		{
			return {"code_post_gfx_mp", "common_mp", "localized_common_mp"};
		}

		std::string find_script_source(const std::string& name)
		{
			const auto find_source = [](const std::string& script)
			{
				return zonetool::iw5::converter::iw6::script::strip_comments(find_rawfile_text(script + ".gsc"));
			};

			namespace destructibles = zonetool::iw3::converter::iw6::destructibles;

			if (name == "common_scripts/_destructible_types")
			{
				const auto types = find_source("maps/mp/_destructible_types");
				return final_target::is_active() ? destructibles::convert_names(types) : destructibles::convert_types(types, find_source("maps/mp/_destructible"));
			}

			return name == "common_scripts/_destructible" ? destructibles::convert_names(find_source("maps/mp/_destructible")) : find_source(name);
		}

		std::optional<bool> is_looping_sound(const std::string& name)
		{
			const auto sound = find_as<zonetool::iw3::snd_alias_list_t>(zonetool::iw3::ASSET_TYPE_SOUND, name.data());
			if (!sound || !sound->count)
			{
				return {};
			}

			zonetool::iw3::SoundAliasFlags flags{};
			flags.intValue = sound->head->flags;
			return flags.looping != 0;
		}

		void dump_script_assets(const zonetool::iw5::converter::iw6::level::script_assets& assets)
		{
			namespace source = zonetool::iw3;

			const auto dump_names = [](const source::XAssetType type, const std::set<std::string>& names, const std::size_t prefix = 0)
			{
				for (const auto& name : names)
				{
					source::dump_required_asset(type, type == source::ASSET_TYPE_SOUND ? name : utils::string::to_lower(name.substr(prefix)), &definition());
				}
			};

			dump_names(source::ASSET_TYPE_XMODEL, assets.models);
			dump_names(source::ASSET_TYPE_FX, assets.effects, "fx/"sv.size());
			dump_names(source::ASSET_TYPE_SOUND, assets.sounds);
			dump_names(source::ASSET_TYPE_SOUND, assets.looping_sounds);
			dump_names(source::ASSET_TYPE_XANIMPARTS, assets.anims);
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw5::converter::iw6::stock_names::set_iw6_folder(target_game_path);
		}

		void finish(const std::string& zone)
		{
			zonetool::iw5::converter::iw6::level::finish(zone, find_rawfile_text, {find_script_source, is_looping_sound, dump_script_assets});
		}
	}

	const converter& definition()
	{
		static const converter iw3_iw6
		{
			.source = "iw3",
			.target = "iw6",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw3_iw6;
	}
}
