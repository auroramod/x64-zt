#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

#include <iw4_iw5/assets/clipmap.hpp>
#include <iw4_iw5/assets/comworld.hpp>
#include <iw4_iw5/assets/fx.hpp>
#include <iw4_iw5/assets/game_world.hpp>
#include <iw4_iw5/assets/gfx_image.hpp>
#include <iw4_iw5/assets/gfxworld.hpp>
#include <iw4_iw5/assets/mapents.hpp>
#include <iw4_iw5/assets/material.hpp>
#include <iw4_iw5/assets/xanim_parts.hpp>
#include <iw4_iw5/assets/xmodel.hpp>
#include <iw5_iw6/assets/clipmap.hpp>
#include <iw5_iw6/assets/comworld.hpp>
#include <iw5_iw6/assets/fxeffectdef.hpp>
#include <iw5_iw6/assets/gfximage.hpp>
#include <iw5_iw6/assets/gfxworld.hpp>
#include <iw5_iw6/assets/glassworld.hpp>
#include <iw5_iw6/assets/mapents.hpp>
#include <iw5_iw6/assets/material.hpp>
#include <iw5_iw6/assets/xanim.hpp>
#include <iw5_iw6/assets/xmodel.hpp>
#include <iw5_iw6/assets/xsurface.hpp>

namespace zonetool::convert::iw4_iw6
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
			namespace target = zonetool::iw5::converter::iw6;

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
			namespace target = zonetool::iw5::converter::iw6;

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
	}

	const converter& definition()
	{
		static const converter iw4_iw6
		{
			.source = "iw4",
			.target = "iw6",
			.dump_asset = dump_asset,
			.required_zones = required_zones,
		};

		return iw4_iw6;
	}
}
