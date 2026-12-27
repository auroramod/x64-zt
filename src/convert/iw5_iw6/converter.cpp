#include <std_include.hpp>
#include "converter.hpp"
#include "include.hpp"

#include <game.hpp>
#include <formats/archives/iwd.hpp>
#include <zone/final_target.hpp>

#include "assets/clipmap.hpp"
#include "assets/comworld.hpp"
#include "assets/fxeffectdef.hpp"
#include "assets/fxworld.hpp"
#include "assets/gfximage.hpp"
#include "assets/gfxlightdef.hpp"
#include "assets/gfxworld.hpp"
#include "assets/glassworld.hpp"
#include "assets/level.hpp"
#include "assets/loadedsound.hpp"
#include "assets/mapents.hpp"
#include "assets/material.hpp"
#include "assets/physcollmap.hpp"
#include "assets/physpreset.hpp"
#include "assets/script.hpp"
#include "assets/sound.hpp"
#include "assets/soundcurve.hpp"
#include "assets/xanim.hpp"
#include "assets/xmodel.hpp"
#include "assets/xsurface.hpp"

namespace zonetool::convert::iw5_iw6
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

		std::string get_rawfile_text(zonetool::iw5::RawFile* asset)
		{
			return asset && asset->buffer ? zonetool::iw5::rawfile::text(asset) : std::string();
		}

		std::string find_rawfile_text(const std::string& name)
		{
			return get_rawfile_text(static_cast<zonetool::iw5::RawFile*>(db_find_asset(zonetool::iw5::ASSET_TYPE_RAWFILE, name)));
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw5;
			namespace target = zonetool::iw5::converter::iw6;

			target::set_source_game(target::source_game::iw5);

			switch (type)
			{
			case source::ASSET_TYPE_PHYSPRESET:
				target::physpreset::dump(header_as<source::PhysPreset>(header));
				break;
			case source::ASSET_TYPE_PHYSCOLLMAP:
				target::physcollmap::dump(header_as<source::PhysCollmap>(header));
				break;
			case source::ASSET_TYPE_XANIMPARTS:
				target::xanim::dump(header_as<source::XAnimParts>(header));
				break;
			case source::ASSET_TYPE_XMODEL_SURFS:
				target::xsurface::dump(header_as<source::XModelSurfs>(header));
				break;
			case source::ASSET_TYPE_XMODEL:
				target::xmodel::dump(header_as<source::XModel>(header));
				break;
			case source::ASSET_TYPE_MATERIAL:
			{
				const auto material = header_as<source::Material>(header);
				remap_shadow_techset(material->techniqueSet.get(), &source::MaterialTechniqueSet::remappedTechniqueSet, source::ASSET_TYPE_TECHNIQUE_SET);
				target::material::dump(material);
				break;
			}
			case source::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<source::GfxImage>(header));
				break;
			case source::ASSET_TYPE_SOUND:
				target::sound::dump(header_as<source::snd_alias_list_t>(header));
				break;
			case source::ASSET_TYPE_SOUND_CURVE:
				target::soundcurve::dump(header_as<source::SndCurve>(header));
				break;
			case source::ASSET_TYPE_LOADED_SOUND:
				target::loadedsound::dump(header_as<source::LoadedSound>(header));
				break;
			case source::ASSET_TYPE_CLIPMAP:
				target::clipmap::dump(header_as<source::clipMap_t>(header));
				break;
			case source::ASSET_TYPE_COMWORLD:
				target::comworld::dump(header_as<source::ComWorld>(header));
				break;
			case source::ASSET_TYPE_GLASSWORLD:
				target::glassworld::dump(header_as<source::GlassWorld>(header));
				break;
			case source::ASSET_TYPE_MAP_ENTS:
				target::mapents::dump(header_as<source::MapEnts>(header));
				break;
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(header_as<source::FxWorld>(header));
				break;
			case source::ASSET_TYPE_GFXWORLD:
			{
				const auto world = header_as<source::GfxWorld>(header);
				target::gfxworld::dump(world, find_as<source::clipMap_t>(source::ASSET_TYPE_CLIPMAP, world->name.get()),
					find_as<source::ComWorld>(source::ASSET_TYPE_COMWORLD, world->name.get()));
				break;
			}
			case source::ASSET_TYPE_LIGHT_DEF:
				target::gfxlightdef::dump(header_as<source::GfxLightDef>(header));
				break;
			case source::ASSET_TYPE_FX:
				target::fxeffectdef::dump(header_as<source::FxEffectDef>(header));
				break;
			case source::ASSET_TYPE_RAWFILE:
			{
				const auto asset = header_as<source::RawFile>(header);
				if (!target::level::collect_rawfile(asset->name.get(), get_rawfile_text(asset)))
				{
					source::rawfile::dump(asset);
				}
				break;
			}
			case source::ASSET_TYPE_SCRIPTFILE:
				target::level::collect_scriptfile(header_as<source::ScriptFile>(header));
				break;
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
			namespace script = zonetool::iw5::converter::iw6::script;

			const auto asset = find_as<zonetool::iw5::ScriptFile>(zonetool::iw5::ASSET_TYPE_SCRIPTFILE, script::asset_name(name).data());
			return asset ? script::strip_comments(script::decompile(asset)) : std::string();
		}

		std::optional<bool> is_looping_sound(const std::string& name)
		{
			const auto sound = find_as<zonetool::iw5::snd_alias_list_t>(zonetool::iw5::ASSET_TYPE_SOUND, name.data());
			return sound && sound->count ? std::optional<bool>(sound->head->flags.looping != 0) : std::nullopt;
		}

		void dump_script_assets(const zonetool::iw5::converter::iw6::level::script_assets& assets)
		{
			namespace source = zonetool::iw5;

			const auto dump_names = [](const source::XAssetType type, const std::set<std::string>& names, const std::size_t prefix = 0)
			{
				for (const auto& name : names)
				{
					source::dump_required_asset(type, name.substr(prefix), &definition());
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
			namespace target = zonetool::iw5::converter::iw6;

			target::level::finish(zone, find_rawfile_text, {find_script_source, is_looping_sound, dump_script_assets});
			if (final_target::is_active())
			{
				const auto world = find_as<zonetool::iw5::FxWorld>(zonetool::iw5::ASSET_TYPE_FXWORLD, std::format("maps/mp/{}.d3dbsp", zone).data());
				dump_script_assets({.effects = target::fxworld::get_glass_effects(world)});
			}
		}
	}

	const converter& definition()
	{
		static const converter iw5_iw6
		{
			.source = "iw5",
			.target = "iw6",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw5_iw6;
	}
}
