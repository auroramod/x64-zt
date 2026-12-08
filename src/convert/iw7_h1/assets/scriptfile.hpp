#pragma once

namespace zonetool::iw7::converter::h1::scriptfile
{
	void dump(ScriptFile* asset);
	void dump_rawfile(RawFile* asset);
	std::array<float, 3> get_sky_color_scale();
	void finish();
}
