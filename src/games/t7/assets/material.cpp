#include <std_include.hpp>
#include "material.hpp"

namespace zonetool::t7
{
	namespace
	{
		void read_shader(auto& reader, auto*& field)
		{
			if (const auto shader = reader.read_single(field, 7))
			{
				reader.read_string(shader->name);
				reader.read_string(shader->extraDef);
				reader.read_array(shader->prog.loadDef.program, 0, shader->prog.loadDef.programSize);
			}
		}

		void read_args(auto& reader, MaterialDrawMethod* method)
		{
			if (const auto args = reader.read_array(method->args, 7, method->stableArgCount))
			{
				for (auto i = 0; i < method->stableArgCount; i++)
				{
					if (!args[i].type)
					{
						reader.read_single(args[i].u.literalConst, 3);
					}
				}
			}
		}

		void read_draw_method(auto& reader, MaterialDrawMethod* method)
		{
			read_shader(reader, method->vertexShader);
			read_shader(reader, method->localShader);
			reader.read_single(method->vertexDecl, 3);
			read_shader(reader, method->pixelShader);
			read_shader(reader, method->geometryShader);
			read_shader(reader, method->hullShader);
			read_shader(reader, method->domainShader);
			read_args(reader, method);
		}

		void read_technique(auto& reader, MaterialTechnique*& field)
		{
			if (const auto technique = reader.read_single(field, 7))
			{
				for (auto& method : technique->drawMethods)
				{
					read_draw_method(reader, &method);
				}

				reader.read_string(technique->name);
				reader.read_single(technique->stateMap, 3);
			}
		}

		void read_static_buffer(auto& reader, MaterialStaticConstantBuffer*& field)
		{
			if (const auto buffer = reader.read_single(field, 15))
			{
				reader.push_stream(XFILE_BLOCK_PHYSICAL);
				reader.read_array(buffer->data.loadDef.initData, 0xFF, buffer->data.loadDef.initDataSize);
				reader.pop_stream();
				reader.read_string(buffer->name);
			}
		}

		void read_texture_table(auto& reader, Material* asset)
		{
			if (const auto textures = reader.read_array(asset->textureTable, 7, asset->textureCount))
			{
				for (auto i = 0; i < asset->textureCount; i++)
				{
					reader.read_asset(ASSET_TYPE_IMAGE, textures[i].image);
				}
			}
		}
	}

	void techset::read(auto& reader, MaterialTechniqueSet* asset)
	{
		reader.read_string(asset->name);
		for (auto& technique : asset->techniques)
		{
			read_technique(reader, technique);
		}
	}

	void material::read(auto& reader, Material* asset)
	{
		reader.read_string(asset->info.name);
		for (auto& buffers : asset->constantBufferInfo.constantBuffers)
		{
			for (auto* list : {&buffers.dsStatic, &buffers.vsStatic, &buffers.psStatic})
			{
				for (auto& buffer : *list)
				{
					read_static_buffer(reader, buffer);
				}
			}
		}

		reader.read_asset(ASSET_TYPE_TECHNIQUE_SET, asset->techniqueSet);
		read_texture_table(reader, asset);
		reader.read_array(asset->samplerTable, 15, asset->samplerCount);
		reader.read_array(asset->constantTable, 15, asset->constantCount);
		reader.read_asset(ASSET_TYPE_MATERIAL, asset->enemyMaterial);
	}

	void texture_combo::read(auto& reader, TextureCombo* asset)
	{
		reader.read_string(asset->name);
		if (const auto entries = reader.read_array(asset->entries, 7, asset->entryCount))
		{
			for (auto i = 0; i < asset->entryCount; i++)
			{
				if (const auto materials = reader.read_array(entries[i].materials, 7, entries[i].materialCount))
				{
					for (auto j = 0; j < entries[i].materialCount; j++)
					{
						reader.read_asset(ASSET_TYPE_MATERIAL, materials[j].material);
					}
				}

				reader.read_asset(ASSET_TYPE_IMAGE, entries[i].image);
			}
		}

		for (auto& image : asset->images)
		{
			reader.read_asset(ASSET_TYPE_IMAGE, image.image);
		}
	}
}

namespace zonetool::t7
{
	template void techset::read(zone_reader&, MaterialTechniqueSet*);
	template void techset::read(zone_script_writer&, MaterialTechniqueSet*);
	template void material::read(zone_reader&, Material*);
	template void material::read(zone_script_writer&, Material*);
	template void texture_combo::read(zone_reader&, TextureCombo*);
	template void texture_combo::read(zone_script_writer&, TextureCombo*);
}
