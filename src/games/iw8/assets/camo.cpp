#include <std_include.hpp>
#include "camo.hpp"

namespace zonetool::iw8
{
	void camo::read(zone_reader& reader, Camo* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.read_script_string(asset->internalName);
		if (const auto defs = reader.read_array(asset->textureDefs, 7, asset->textureDefCount))
		{
			for (auto i = 0u; i < asset->textureDefCount; i++)
			{
				reader.read_asset(ASSET_TYPE_IMAGE, defs[i].image);
			}
		}
		reader.pop_stream();
	}

	void camo::read_164(zone_reader& reader, Camo_164* raw, Camo* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(raw->base.name);
		reader.read_script_string(raw->base.internalName);
		if (const auto defs = reader.read_array(raw->base.textureDefs, 7, raw->base.textureDefCount))
		{
			for (auto i = 0u; i < raw->base.textureDefCount; i++)
			{
				reader.read_asset(ASSET_TYPE_IMAGE, defs[i].image);
			}
		}
		reader.read_asset(ASSET_TYPE_VFX, raw->fxA.particleSystemDef);
		reader.read_script_strings(raw->extraStrings, std::size(raw->extraStrings));
		reader.read_asset(ASSET_TYPE_VFX, raw->fxB.particleSystemDef);
		reader.pop_stream();

		*asset = raw->base;
	}
}
