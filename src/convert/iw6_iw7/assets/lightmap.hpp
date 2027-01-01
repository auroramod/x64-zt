#pragma once

namespace zonetool::iw6::converter::iw7::lightmap
{
	enum class light_owner : std::uint8_t // the primary light that the visibility belongs to
	{
		unknown,
		none,
		sun,
		local,
	};

	void dump(const GfxWorld* asset);
}
