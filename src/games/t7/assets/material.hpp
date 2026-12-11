#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class techset
	{
	public:
		static void read(auto& reader, MaterialTechniqueSet* asset);
	};

	class material
	{
	public:
		static void read(auto& reader, Material* asset);
	};

	class texture_combo
	{
	public:
		static void read(auto& reader, TextureCombo* asset);
	};
}
