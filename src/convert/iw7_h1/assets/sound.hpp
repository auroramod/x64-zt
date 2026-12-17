#pragma once

namespace zonetool::iw7::converter::h1::sound
{
	void add_bank(SndBank* asset);
	bool dump_used(const std::string& name);
	std::optional<std::string> map_ambience();
	void finish();
}
