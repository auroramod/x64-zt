#pragma once

namespace zonetool::iw6
{
	namespace converter::h1
	{
		namespace scriptfile
		{
			std::string convert_name(std::string gsc_name);
			std::string decompile_script(ScriptFile* asset);
			std::string get_map_dvar(const std::string& name, const std::string& default_value);
			void dump(ScriptFile* asset);
		}
	}
}