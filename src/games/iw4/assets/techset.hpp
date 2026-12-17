#pragma once
#include "../iw4.hpp"

namespace zonetool::iw4
{
	class vertex_decl
	{
	public:
		static void read(zone_reader32& reader, VertexDecl* asset);
	};

	class vertex_shader
	{
	public:
		static void read(zone_reader32& reader, VertexShader* asset);
	};

	class pixel_shader
	{
	public:
		static void read(zone_reader32& reader, PixelShader* asset);
	};

	class tech_set
	{
	public:
		static void read(zone_reader32& reader, MaterialTechniqueSet* asset);
	};
}
