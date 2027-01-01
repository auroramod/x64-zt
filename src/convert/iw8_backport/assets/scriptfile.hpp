#pragma once

#include <xsk/gsc/engine/iw8.hpp>

namespace zonetool::iw8::converter::backport::scriptfile
{
	class gsc_120_context : public xsk::gsc::context
	{
	public:
		gsc_120_context();
	};

	struct script_source
	{
		std::string name;
		std::string text;
		xsk::gsc::assembly::ptr assembly;
		std::unordered_map<std::string, xsk::gsc::function*> functions;
		bool in_zone;
	};

	void dump(ScriptFile* asset);
	void dump_pending();
}
