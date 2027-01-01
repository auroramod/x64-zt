#include <std_include.hpp>
#include "stterrain.hpp"

namespace zonetool::iw8
{
	namespace
	{
		std::size_t vertex_data_size(const StMesh& mesh)
		{
			return (mesh.flags & ST_MESH_GPU_GENERATE ? 4 : 8) * mesh.vertexCount;
		}

		std::size_t layer_mask_size(const StMesh& mesh)
		{
			return mesh.flags & ST_MESH_LAYER_MASK ? 4 * (mesh.triCount - mesh.cutoutTriCount) : 0;
		}

		template <typename Walk>
		void walk_mesh(Walk walk, StMesh& mesh)
		{
			walk.array(mesh.vd0.data, vertex_data_size(mesh), 127);
			walk.array(mesh.layerMask.data, layer_mask_size(mesh), 127);
			walk.array(mesh.indices, 3 * mesh.triCount, 3);
			walk.asset(ASSET_TYPE_STREAM_KEY, mesh.streamKey);
		}

		template <typename Walk>
		void walk_grid(Walk walk, StTerrainGrid& grid)
		{
			if (const auto levels = walk.array(grid.levels, grid.numLevels, 7))
			{
				for (auto i = 0u; i < grid.numLevels; i++)
				{
					const auto count = levels[i].width * levels[i].height;
					if (const auto nodes = walk.array(levels[i].nodes, count, 7))
					{
						for (auto j = 0u; j < count; j++)
						{
							walk_mesh(walk, nodes[j].mesh);
						}
					}
				}
			}
		}

		template <typename Walk>
		void walk_surface(Walk walk, StDiskTerrainSurface& surface)
		{
			walk.array(surface.highLODIndices, surface.highLODIndexCount, 3);
			walk_grid(walk, surface.grid);

			if (const auto layers = walk.array(surface.layerMaterials, surface.layerMaterialsCount, 7))
			{
				for (auto i = 0u; i < surface.layerMaterialsCount; i++)
				{
					walk.asset(ASSET_TYPE_MATERIAL, layers[i].material);
					walk.array(layers[i].materialTextureIdxs, 4, 1);
				}
			}

			walk.array(surface.displacementScales, surface.displacementScalesCount, 3);
			walk.array(surface.clutterLayers, surface.clutterLayerCount, 3);
			walk.asset(ASSET_TYPE_STREAM_KEY, surface.clutterSampleBitmask.streamKey);
			walk.array(surface.clutterSampleBitmask.bitmask, surface.clutterSampleBitmask.wordCount, 3);
			walk.array(surface.clutterTileInstanceCounts, surface.clutterTileCount, 3);
			walk.array(surface.layerMaskMapIdxs, surface.layerMaskMapIdxsCount, 1);
			walk.asset(ASSET_TYPE_IMAGE, surface.heightMap);
			walk.asset(ASSET_TYPE_IMAGE, surface.cutoutMap);
			walk.asset(ASSET_TYPE_IMAGE, surface.combinedAlbedoMap);
			walk.asset(ASSET_TYPE_IMAGE, surface.combinedNogMap);
		}

		template <typename Walk>
		void walk_st_terrain(Walk walk, StTerrain& asset)
		{

			if (const auto surfaces = walk.array(asset.surfaces, asset.surfaceCount, 7))
			{
				for (auto i = 0u; i < asset.surfaceCount; i++)
				{
					walk_surface(walk, surfaces[i]);
				}
			}

			walk.array(asset.maps, asset.mapsCount, 3);
			walk_asset_array(walk, ASSET_TYPE_IMAGE, asset.flattenedImages, asset.flattenedImagesCount);
			walk.array(asset.clutterSamplePoints.samplePoints, asset.clutterSamplePoints.sampleCount, 3);

			if (const auto lightmaps = walk.array(asset.lightmaps, asset.lightmapCount, 7))
			{
				for (auto i = 0u; i < asset.lightmapCount; i++)
				{
					for (auto& image : lightmaps[i].images)
					{
						walk.asset(ASSET_TYPE_IMAGE, image);
					}
				}
			}
		}
	}

	void st_terrain::read(zone_reader& reader, StTerrain* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		if (is_loading_164())
		{
			auto walk = read_walk{reader};
			auto* raw_surfs = reinterpret_cast<StDiskTerrainSurface_164*>(asset->surfaces);
			if (reader.read_array(raw_surfs, 7, asset->surfaceCount))
			{
				auto* conv = reader.allocate<StDiskTerrainSurface>(asset->surfaceCount);
				for (auto i = 0u; i < asset->surfaceCount; i++)
				{
					auto& s = raw_surfs[i];
					auto& d = conv[i];
					std::memcpy(&d, s.prefixA, sizeof(s.prefixA));
					d.grid = s.grid.grid;
					std::memcpy(reinterpret_cast<char*>(&d.grid) + sizeof(StTerrainGrid), s.mid, sizeof(s.mid));
					std::memcpy(&d.layerMaterialsCount, s.prefixB, sizeof(s.prefixB));
					walk.array(d.highLODIndices, d.highLODIndexCount, 3);
					walk_grid(walk, d.grid);
					walk_asset_array(walk, ASSET_TYPE_STREAM_KEY, s.grid.streamKeys, s.grid.streamKeyCount);

					if (const auto layers = walk.array(d.layerMaterials, d.layerMaterialsCount, 7))
					{
						for (auto j = 0u; j < d.layerMaterialsCount; j++)
						{
							walk.asset(ASSET_TYPE_MATERIAL, layers[j].material);
							walk.array(layers[j].materialTextureIdxs, 4, 1);
						}
					}

					walk.array(d.displacementScales, d.displacementScalesCount, 3);

					auto* raw_clutter = reinterpret_cast<StTerrainClutterLayer_164*>(d.clutterLayers);
					if (reader.read_array(raw_clutter, 3, d.clutterLayerCount))
					{
						auto* dst_clutter = reader.allocate<StTerrainClutterLayer>(d.clutterLayerCount);
						for (auto j = 0u; j < d.clutterLayerCount; j++)
						{
							const auto& src = raw_clutter[j];
							auto& dst = dst_clutter[j];
							dst.sampleOffset = src.sampleOffset;
							dst.bitmaskOffset = src.tileInstanceCountOffset * 64;
							std::memcpy(dst.tileCount, src.tileCount, sizeof(StTerrainClutterLayer_164) - offsetof(StTerrainClutterLayer_164, tileCount));
							dst.useSurfaceNormal = src.useSurfaceNormal & 1u;
						}
						d.clutterLayers = dst_clutter;
					}
					else
					{
						d.clutterLayers = nullptr;
					}

					auto& cb = s.clutterBlock;
					reader.read_asset(ASSET_TYPE_STREAM_KEY, cb.streamKey);
					reader.read_array(cb.tileInstanceCounts, 3, cb.tileCount);
					reader.read_array(cb.tileBitmaskAddresses, 3, cb.tileCount);
					reader.read_array(cb.bitmask, 3, cb.wordCount);

					reader.read_array(s.layerMaskMapIdxs, 1, s.layerMaskMapIdxsCount);
					reader.read_asset(ASSET_TYPE_IMAGE, s.heightMap);
					reader.read_asset(ASSET_TYPE_IMAGE, s.heightMapMip1);
					reader.read_asset(ASSET_TYPE_IMAGE, s.cutoutMap);
					reader.read_asset(ASSET_TYPE_IMAGE, s.combinedAlbedoMap);
					reader.read_asset(ASSET_TYPE_IMAGE, s.combinedNogMap);

					d.clutterSampleBitmask.streamKey = cb.streamKey;
					d.clutterSampleBitmask.wordCount = cb.wordCount;
					d.clutterSampleBitmask.bitmask = cb.bitmask;
					d.clutterTileCount = cb.tileCount;
					d.clutterTileInstanceCounts = cb.tileInstanceCounts;
					d.layerMaskMapIdxsCount = s.layerMaskMapIdxsCount;
					d.layerMaskMapIdxs = s.layerMaskMapIdxs;
					d.heightMap = s.heightMap;
					d.cutoutMap = s.cutoutMap;
					d.combinedAlbedoMap = s.combinedAlbedoMap;
					d.combinedNogMap = s.combinedNogMap;
					d.combinedMapStreamRadiusInvSq = s.combinedMapStreamRadiusInvSq;
					d.lightmapIndex = s.lightmapIndex;
				}
				register_converted_164(raw_surfs, conv);
				asset->surfaces = conv;
			}
			else if (raw_surfs)
			{
				asset->surfaces = static_cast<StDiskTerrainSurface*>(find_converted_164(raw_surfs));
			}

			walk.array(asset->maps, asset->mapsCount, 3);
			walk_asset_array(walk, ASSET_TYPE_IMAGE, asset->flattenedImages, asset->flattenedImagesCount);
			walk.array(asset->clutterSamplePoints.samplePoints, asset->clutterSamplePoints.sampleCount, 3);

			if (const auto lightmaps = walk.array(asset->lightmaps, asset->lightmapCount, 7))
			{
				for (auto i = 0u; i < asset->lightmapCount; i++)
				{
					for (auto& image : lightmaps[i].images)
					{
						walk.asset(ASSET_TYPE_IMAGE, image);
					}
				}
			}
		}
		else
		{
			walk_st_terrain(read_walk{reader}, *asset);
		}
		reader.pop_stream();
	}

	void st_terrain::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_st_terrain(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void st_terrain::dump(StTerrain* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("stterrain\\"s + asset->name + ".stterrainb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_st_terrain(dump_walk{dump}, *asset);
		dump.close();
	}

	StTerrain* st_terrain::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("stterrain\\"s + name + ".stterrainb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing stterrain \"%s\"...", name.data());

		auto* asset = read.read_single<StTerrain>();
		asset->name = read.read_string();
		walk_st_terrain(parse_walk{read}, *asset);
		read.close();
		return asset;
	}

	void st_terrain::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<StTerrain>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void st_terrain::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_st_terrain(depend_walk{zone}, *this->asset_);
	}

	std::string st_terrain::name()
	{
		return this->name_;
	}

	std::int32_t st_terrain::type()
	{
		return ASSET_TYPE_ST_TERRAIN;
	}
}
