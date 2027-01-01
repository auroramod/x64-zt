#include <std_include.hpp>
#include "hudoutline.hpp"

namespace zonetool::iw9
{
	template <typename Walk>
	void hud_outline::walk(Walk, HudOutlineDef&)
	{
	}

	template class walked_asset<hud_outline, HudOutlineDef, ASSET_TYPE_HUDOUTLINE>;

	template <typename Walk>
	void nameplate_settings::walk(Walk, NameplateSettings&)
	{
	}

	template class walked_asset<nameplate_settings, NameplateSettings, ASSET_TYPE_NAMEPLATESETTINGS>;
}
