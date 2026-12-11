#pragma once
#include "../t7.hpp"

namespace zonetool::t7
{
	class light_description
	{
	public:
		static constexpr std::size_t alignment = 15;
		static void read(auto& reader, LightDescription* asset);
	};

	class light_def
	{
	public:
		static void read(auto& reader, GfxLightDef* asset);
	};

	class new_lensflare_def
	{
	public:
		static constexpr std::size_t alignment = 15;
		static void read(auto& reader, NewLensflareDef* asset);
	};

	class fx
	{
	public:
		static void read(auto& reader, FxEffectDef* asset);
	};
}
