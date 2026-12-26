#include <std_include.hpp>
#include "converter.hpp"
#include "include.hpp"

#include <game.hpp>
#include <formats/archives/iwd.hpp>

#include "assets/clipmap.hpp"
#include "assets/comworld.hpp"
#include "assets/fxeffectdef.hpp"
#include "assets/fxworld.hpp"
#include "assets/gfximage.hpp"
#include "assets/gfxlightdef.hpp"
#include "assets/gfxworld.hpp"
#include "assets/glassworld.hpp"
#include "assets/loadedsound.hpp"
#include "assets/mapents.hpp"
#include "assets/material.hpp"
#include "assets/physcollmap.hpp"
#include "assets/physpreset.hpp"
#include "assets/rawfile.hpp"
#include "assets/sound.hpp"
#include "assets/soundcurve.hpp"
#include "assets/techset.hpp"
#include "assets/tracerdef.hpp"
#include "assets/weaponattachment.hpp"
#include "assets/weapondef.hpp"
#include "assets/xanim.hpp"
#include "assets/xmodel.hpp"
#include "assets/xsurface.hpp"

namespace zonetool::convert::iw5_h1
{
	namespace
	{
		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw5;
			namespace target = zonetool::iw5::converter::h1;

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
				target::material::dump(header_as<source::Material>(header));
				break;
			case source::ASSET_TYPE_IMAGE:
				target::gfximage::dump(header_as<source::GfxImage>(header));
				break;
			case source::ASSET_TYPE_SOUND:
				target::sound::dump(header_as<source::snd_alias_list_t>(header));
				break;
			case source::ASSET_TYPE_LOADED_SOUND:
				target::loadedsound::dump(header_as<source::LoadedSound>(header));
				break;
			case source::ASSET_TYPE_SOUND_CURVE:
				target::soundcurve::dump(header_as<source::SndCurve>(header));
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
				target::gfxworld::dump(header_as<source::GfxWorld>(header));
				break;
			case source::ASSET_TYPE_LIGHT_DEF:
				target::gfxlightdef::dump(header_as<source::GfxLightDef>(header));
				break;
			case source::ASSET_TYPE_ATTACHMENT:
				target::weaponattachment::dump(header_as<source::WeaponAttachment>(header));
				break;
			case source::ASSET_TYPE_WEAPON:
				target::weapondef::dump(header_as<source::WeaponCompleteDef>(header));
				break;
			case source::ASSET_TYPE_FX:
				target::fxeffectdef::dump(header_as<source::FxEffectDef>(header));
				break;
			case source::ASSET_TYPE_RAWFILE:
			{
				const auto asset = header_as<source::RawFile>(header);
				target::rawfile::dump(asset->name.get(), asset->buffer ? source::rawfile::text(asset) : std::string());
				break;
			}
			case source::ASSET_TYPE_STRINGTABLE:
				source::string_table::dump(header_as<source::StringTable>(header));
				break;
			case source::ASSET_TYPE_TRACER:
				target::tracer_def::dump(header_as<source::TracerDef>(header));
				break;
			default:
				break;
			}
		}

		std::vector<std::string> required_zones(const std::string&)
		{
			return {"common_mp"};
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw5::converter::h1::techset::set_h1_folder(target_game_path);
		}

		std::string find_rawfile_text(const std::string& name)
		{
			const auto asset = static_cast<zonetool::iw5::RawFile*>(db_find_asset(zonetool::iw5::ASSET_TYPE_RAWFILE, name));
			return asset && asset->buffer ? zonetool::iw5::rawfile::text(asset) : std::string();
		}

		void finish(const std::string&)
		{
			zonetool::iw5::converter::h1::rawfile::finish(find_rawfile_text);
			zonetool::iw5::converter::h1::techset::dump_used();
		}
	}

	const converter& definition()
	{
		static const converter iw5_h1
		{
			.source = "iw5",
			.target = "h1",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw5_h1;
	}
}
