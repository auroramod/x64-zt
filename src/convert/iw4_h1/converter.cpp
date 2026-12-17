#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

#include <iw4_iw5/assets/clipmap.hpp>
#include <iw4_iw5/assets/comworld.hpp>
#include <iw4_iw5/assets/fx.hpp>
#include <iw4_iw5/assets/fxworld.hpp>
#include <iw4_iw5/assets/game_world.hpp>
#include <iw4_iw5/assets/gfxlightdef.hpp>
#include <iw4_iw5/assets/gfx_image.hpp>
#include <iw4_iw5/assets/gfxworld.hpp>
#include <iw4_iw5/assets/mapents.hpp>
#include <iw4_iw5/assets/material.hpp>
#include <iw4_iw5/assets/physcollmap.hpp>
#include <iw4_iw5/assets/physpreset.hpp>
#include <iw4_iw5/assets/sound.hpp>
#include <iw4_iw5/assets/xanim_parts.hpp>
#include <iw4_iw5/assets/xmodel.hpp>
#include <iw5_h1/assets/clipmap.hpp>
#include <iw5_h1/assets/comworld.hpp>
#include <iw5_h1/assets/fxeffectdef.hpp>
#include <iw5_h1/assets/fxworld.hpp>
#include <iw5_h1/assets/gfxlightdef.hpp>
#include <iw5_h1/assets/gfximage.hpp>
#include <iw5_h1/assets/gfxworld.hpp>
#include <iw5_h1/assets/glassworld.hpp>
#include <iw5_h1/assets/mapents.hpp>
#include <iw5_h1/assets/material.hpp>
#include <iw5_h1/assets/techset.hpp>
#include <iw5_h1/assets/physcollmap.hpp>
#include <iw5_h1/assets/physpreset.hpp>
#include <iw5_h1/assets/rawfile.hpp>
#include <iw5_h1/assets/loadedsound.hpp>
#include <iw5_h1/assets/sound.hpp>
#include <iw5_h1/assets/soundcurve.hpp>
#include <iw5_h1/assets/xanim.hpp>
#include <iw5_h1/assets/xmodel.hpp>
#include <iw5_h1/assets/xsurface.hpp>

namespace zonetool::convert::iw4_h1
{
	namespace
	{
		template <typename S>
		S* header_as(void* header)
		{
			return static_cast<S*>(header);
		}

		void dump_model(zonetool::iw5::XModel* model)
		{
			namespace target = zonetool::iw5::converter::h1;

			for (auto i = 0; i < model->numLods; i++)
			{
				const auto surfaces = model->lodInfo[i].modelSurfs.get();
				if (surfaces)
				{
					target::xsurface::dump(surfaces);
				}
			}

			target::xmodel::dump(model);
		}

		void dump_asset(const std::int32_t type, void* header)
		{
			namespace source = zonetool::iw4;
			namespace stage = zonetool::iw4::converter::iw5;
			namespace target = zonetool::iw5::converter::h1;

			x86::allocator allocator;
			target::set_source_game(target::source_game::iw4);

			switch (type)
			{
			case source::ASSET_TYPE_XANIMPARTS:
			{
				const auto iw4_asset = header_as<source::XAnimParts>(header);
				target::xanim::dump(stage::xanim_parts::convert(iw4_asset));
				break;
			}
			case source::ASSET_TYPE_XMODEL:
			{
				const auto iw4_asset = header_as<source::XModel>(header);
				dump_model(stage::xmodel::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_MATERIAL:
			{
				const auto iw4_asset = header_as<source::Material>(header);
				target::material::dump(stage::material::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_IMAGE:
			{
				const auto iw4_asset = header_as<source::GfxImage>(header);
				target::gfximage::dump(stage::gfx_image::convert(iw4_asset));
				break;
			}
			case source::ASSET_TYPE_COMWORLD:
			{
				const auto iw4_asset = header_as<source::ComWorld>(header);
				target::comworld::dump(stage::comworld::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_CLIPMAP_SP:
			case source::ASSET_TYPE_CLIPMAP_MP:
			{
				const auto iw4_asset = header_as<source::clipMap_t>(header);
				target::clipmap::dump(stage::clipmap::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_MAP_ENTS:
			{
				const auto iw4_asset = header_as<source::MapEnts>(header);
				target::mapents::dump(stage::mapents::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_GFXWORLD:
			{
				const auto iw4_asset = header_as<source::GfxWorld>(header);
				target::gfxworld::dump(stage::gfxworld::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_GAMEWORLD_MP:
				target::glassworld::dump(stage::game_world::convert(header_as<source::GameWorldMp>(header), allocator));
				break;
			case source::ASSET_TYPE_FX:
			{
				const auto iw4_asset = header_as<source::FxEffectDef>(header);
				target::fxeffectdef::dump(stage::fx::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_FXWORLD:
				target::fxworld::dump(stage::fxworld::convert(header_as<source::FxWorld>(header), allocator));
				break;
			case source::ASSET_TYPE_PHYSPRESET:
				target::physpreset::dump(stage::physpreset::convert(header_as<source::PhysPreset>(header), allocator));
				break;
			case source::ASSET_TYPE_PHYSCOLLMAP:
				target::physcollmap::dump(stage::physcollmap::convert(header_as<source::PhysCollmap>(header), allocator));
				break;
			case source::ASSET_TYPE_SOUND:
				target::sound::dump(stage::sound::convert(header_as<source::snd_alias_list_t>(header), allocator));
				break;
			case source::ASSET_TYPE_LOADED_SOUND:
				target::loadedsound::dump(stage::sound::convert(header_as<source::LoadedSound>(header), allocator));
				break;
			case source::ASSET_TYPE_SOUND_CURVE:
				target::soundcurve::dump(stage::sound::convert(header_as<source::SndCurve>(header), allocator));
				break;
			case source::ASSET_TYPE_LIGHT_DEF:
				target::gfxlightdef::dump(stage::gfxlightdef::convert(header_as<source::GfxLightDef>(header), allocator));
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
			const auto asset = static_cast<zonetool::iw4::RawFile*>(db_find_asset(zonetool::iw4::ASSET_TYPE_RAWFILE, name));
			return asset && asset->buffer ? zonetool::iw4::rawfile::text(asset) : std::string();
		}

		bool uses_destructibles(const std::string& zone)
		{
			const auto ents = static_cast<zonetool::iw4::MapEnts*>(db_find_asset(zonetool::iw4::ASSET_TYPE_MAP_ENTS, std::format("maps/mp/{}.d3dbsp", zone)));
			return ents && ents->entityString && std::string_view(ents->entityString.get(), ents->numEntityChars).contains("\"destructible_type\"");
		}

		void finish(const std::string& zone)
		{
			zonetool::iw5::converter::h1::rawfile::finish(find_rawfile_text);
			if (uses_destructibles(zone))
			{
				zonetool::iw5::converter::h1::rawfile::dump_destructible_scripts(find_rawfile_text);
			}

			zonetool::iw5::converter::h1::techset::dump_used();
		}
	}

	const converter& definition()
	{
		static const converter iw4_h1
		{
			.source = "iw4",
			.target = "h1",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw4_h1;
	}
}
