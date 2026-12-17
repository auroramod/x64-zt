#pragma once

namespace zonetool::iw7::converter::h1::xanim
{
	struct notetrack_fx
	{
		std::string fx;
		std::string tag;
		float time;
		float duration;
	};

	bool dump_used(const std::string& name);
	const std::vector<notetrack_fx>& get_notetrack_fx(const std::string& name);
}
