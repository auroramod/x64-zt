#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class phys_preset
	{
	public:
		static void read(auto& reader, PhysPreset* asset);
	};

	class phys_constraints
	{
	public:
		static void read(auto& reader, PhysConstraints* asset);
	};

	class xmodel_mesh
	{
	public:
		static void read(auto& reader, XModelMesh* asset);
	};

	class xmodel
	{
	public:
		static void read(auto& reader, XModel* asset);
	};
}
