#include <std_include.hpp>
#include "xmodel.hpp"

namespace zonetool::iw4
{
	namespace
	{
		void read_surface(zone_reader32& reader, XSurface& surface)
		{
			const auto& counts = surface.vertexInfo.vertCount;
			reader.read_array(surface.vertexInfo.vertsBlend, 1, counts[0] + 3 * counts[1] + 5 * counts[2] + 7 * counts[3]);

			reader.push_stream(XFILE_BLOCK_VERTEX);
			reader.read_array(surface.verticies, 15, surface.vertCount);
			reader.pop_stream();

			if (const auto lists = reader.read_array(surface.rigidVertLists, 3, surface.vertListCount))
			{
				for (auto i = 0; i < surface.vertListCount; i++)
				{
					if (const auto tree = reader.read_single(lists[i].collisionTree, 3))
					{
						reader.read_array(tree->nodes, 15, tree->nodeCount);
						reader.read_array(tree->leafs, 1, tree->leafCount);
					}
				}
			}

			reader.push_stream(XFILE_BLOCK_INDEX);
			reader.read_array(surface.triIndices, 15, surface.triCount);
			reader.pop_stream();
		}

		XModelSurfs* register_surfaces(XModelSurfs* surfaces)
		{
			const std::string name = surfaces->name ? surfaces->name.get() : "";
			if (!name.starts_with(','))
			{
				db_add_asset(ASSET_TYPE_XMODEL_SURFS, name, surfaces);
				return surfaces;
			}

			const auto loaded = static_cast<XModelSurfs*>(db_find_asset(ASSET_TYPE_XMODEL_SURFS, name.substr(1)));
			return loaded ? loaded : surfaces;
		}

		void read_model_surfaces(zone_reader32& reader, XModelLodInfo& lod)
		{
			if (!lod.surfaces.value)
			{
				return;
			}

			reader.push_stream(XFILE_BLOCK_TEMP);
			if (!zone_reader32::is_inline(lod.surfaces.value))
			{
				reader.read_aliased_array(lod.surfaces, 3);
			}
			else
			{
				reader.align(3);
				const auto slot = zone_reader32::is_insert(lod.surfaces.value) ? reader.insert_pointer() : nullptr;
				const auto surfaces = reader.read<XModelSurfs>();

				reader.push_stream(XFILE_BLOCK_VIRTUAL);
				reader.read_string(surfaces->name);
				if (const auto surfs = reader.read_array(surfaces->surfs, 3, lod.numSurfacesInLod))
				{
					for (auto i = 0; i < lod.numSurfacesInLod; i++)
					{
						read_surface(reader, surfs[i]);
					}
				}
				reader.pop_stream();

				lod.surfaces = register_surfaces(reader.duplicate(surfaces));
				if (slot)
				{
					*slot = lod.surfaces.value;
				}
			}
			reader.pop_stream();
		}
	}

	void xmodel::read(zone_reader32& reader, XModel* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);

		const auto bone_count = asset->numBones;
		const auto child_count = asset->numBones - asset->numRootBones;

		if (const auto names = reader.read_array(asset->boneNames, 1, bone_count))
		{
			reader.read_script_strings(names, bone_count);
		}

		reader.read_array(asset->parentList, 0, child_count);
		reader.read_array(asset->tagAngles, 1, child_count);
		reader.read_array(asset->tagPositions, 3, child_count);
		reader.read_array(asset->partClassification, 0, bone_count);
		reader.read_array(asset->animMatrix, 3, bone_count);
		reader.read_asset_array(ASSET_TYPE_MATERIAL, asset->materials, asset->numSurfaces);

		for (auto& lod : asset->lods)
		{
			read_model_surfaces(reader, lod);
		}

		if (const auto surfaces = reader.read_array(asset->collSurfs, 3, asset->numColSurfs))
		{
			for (auto i = 0; i < asset->numColSurfs; i++)
			{
				reader.read_array(surfaces[i].collTris, 3, surfaces[i].numCollTris);
			}
		}

		reader.read_array(asset->boneInfo, 3, bone_count);
		reader.read_asset(ASSET_TYPE_PHYSPRESET, asset->physPreset);
		reader.read_asset(ASSET_TYPE_PHYSCOLLMAP, asset->physCollmap);
		reader.pop_stream();
	}
}
