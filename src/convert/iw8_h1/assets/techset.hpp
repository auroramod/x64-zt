#pragma once
#include "../include.hpp"

namespace zonetool::iw8::converter::h1::techset
{
	struct converted
	{
		std::string name;
		std::string light;
		zonetool::h1::MaterialTechniqueSet* techset;
		std::set<std::int32_t> joined;
		std::map<std::uint32_t, std::uint32_t> textures; // material texture index to name hash
		std::uint32_t constant_rows;
	};

	const MaterialTechnique* find_technique(const MaterialTechniqueSet* techset, std::uint32_t type);
	const converted& get(const MaterialTechnique* technique, const std::set<std::uint32_t>& srgb_textures, const std::string& light);
	void clear();
}
