#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

#include <iw3_iw4/assets/clipmap.hpp>
#include <iw3_iw4/assets/comworld.hpp>
#include <iw3_iw4/assets/fx.hpp>
#include <iw3_iw4/assets/game_world.hpp>
#include <iw3_iw4/assets/gfx_image.hpp>
#include <iw3_iw4/assets/gfxworld.hpp>
#include <iw3_iw4/assets/mapents.hpp>
#include <iw3_iw4/assets/material.hpp>
#include <iw3_iw4/assets/xanim_parts.hpp>
#include <iw3_iw4/assets/xmodel.hpp>
#include <iw4_iw5/assets/clipmap.hpp>
#include <iw4_iw5/assets/comworld.hpp>
#include <iw4_iw5/assets/fx.hpp>
#include <iw4_iw5/assets/fxworld.hpp>
#include <iw4_iw5/assets/game_world.hpp>
#include <iw4_iw5/assets/gfx_image.hpp>
#include <iw4_iw5/assets/gfxworld.hpp>
#include <iw4_iw5/assets/mapents.hpp>
#include <iw4_iw5/assets/material.hpp>
#include <iw4_iw5/assets/xanim_parts.hpp>
#include <iw4_iw5/assets/xmodel.hpp>
#include <iw5_h1/assets/clipmap.hpp>
#include <iw5_h1/assets/comworld.hpp>
#include <iw5_h1/assets/fxeffectdef.hpp>
#include <iw5_h1/assets/fxworld.hpp>
#include <iw5_h1/assets/gfximage.hpp>
#include <iw5_h1/assets/gfxworld.hpp>
#include <iw5_h1/assets/glassworld.hpp>
#include <iw5_h1/assets/mapents.hpp>
#include <iw5_h1/assets/material.hpp>
#include <iw5_h1/assets/techset.hpp>
#include <iw5_h1/assets/xanim.hpp>
#include <iw5_h1/assets/xmodel.hpp>
#include <iw5_h1/assets/xsurface.hpp>

namespace zonetool::convert::iw3_h1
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
			namespace source = zonetool::iw3;
			namespace stage = zonetool::iw4::converter::iw5;
			namespace target = zonetool::iw5::converter::h1;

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
				const auto iw4_asset = source::converter::iw4::material::convert(header_as<source::Material>(header), allocator);
				target::material::dump(stage::material::convert(iw4_asset, allocator));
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
				const auto iw4_asset = source::converter::iw4::comworld::convert(header_as<source::ComWorld>(header), allocator);
				target::comworld::dump(stage::comworld::convert(iw4_asset, allocator));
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
				const auto clip_map = static_cast<source::clipMap_t*>(db_find_asset(source::ASSET_TYPE_CLIPMAP_PVS, map_ents->name.get()));
				const auto iw4_asset = source::converter::iw4::mapents::convert(map_ents, clip_map, allocator);
				target::mapents::dump(stage::mapents::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_GFXWORLD:
			{
				const auto iw4_asset = source::converter::iw4::gfxworld::convert(header_as<source::GfxWorld>(header), allocator);
				target::gfxworld::dump(stage::gfxworld::convert(iw4_asset, allocator));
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
			case source::ASSET_TYPE_FX:
			{
				const auto iw4_asset = source::converter::iw4::fx::convert(header_as<source::FxEffectDef>(header), allocator);
				target::fxeffectdef::dump(stage::fx::convert(iw4_asset, allocator));
				break;
			}
			case source::ASSET_TYPE_RAWFILE:
				source::rawfile::dump(header_as<source::RawFile>(header));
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
			return {"common_mp"};
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			zonetool::iw5::converter::h1::techset::set_h1_folder(target_game_path);
		}

		void finish(const std::string&)
		{
			zonetool::iw5::converter::h1::techset::dump_used();
		}
	}

	const converter& definition()
	{
		static const converter iw3_h1
		{
			.source = "iw3",
			.target = "h1",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw3_h1;
	}
}
