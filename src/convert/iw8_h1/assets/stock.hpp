#pragma once
#include "../include.hpp"

namespace zonetool::iw8::converter::h1::stock
{
	void set_h1_folder(const std::filesystem::path& folder);
	const zonetool::h1::MaterialTechniqueSet* find_techset(const std::string& name);
	const zonetool::h1::Material* find_material(const std::string& techset);
	std::string find_pixel_shader(const std::string& name);
	void dump_shaders(const zonetool::h1::MaterialTechniqueSet* techset);
	void dump_material(zonetool::h1::Material* material, const std::string& techset);
	void clear();
}
