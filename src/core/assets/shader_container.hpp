#pragma once
#include <formats/shaders/dxil.hpp>
#include <io/filesystem.hpp>

namespace zonetool
{
	inline void dump_shader_container(const std::string& name, const std::string_view data)
	{
		const auto container = dxil::find_container(data);
		if (!container)
		{
			ZONETOOL_WARNING("Shader \"%s\" has no program (%zu bytes)", name.data(), data.size());
			return;
		}

		filesystem::file file(utils::string::va("techsets\\%s\\%s.cso", dxil::get_stage_name(*container), name.data()));
		file.open("wb");
		file.write(container->data(), container->size(), 1);
		file.close();
	}
}
