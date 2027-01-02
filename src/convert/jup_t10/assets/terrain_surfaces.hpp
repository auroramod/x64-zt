#pragma once

#include "xsurface.hpp"

namespace zonetool::jup::converter::t10::terrain_surfaces
{
	struct zone_offsets
	{
		unsigned int zone;
		unsigned int vertices;
		unsigned int indices;
		unsigned int clusters;
		unsigned int packed_indices;
	};

	struct layer_blend
	{
		const StTerrainSurface* terrain;
		std::vector<unsigned char> layers;
		unsigned char dominant;
		std::uint64_t material;
	};

	struct decal_material
	{
		const Material* source;
		std::array<unsigned char, 3> tint;
		std::uint64_t name;
	};

	struct surface
	{
		unsigned int blend;
		Bounds bounds;
		std::array<float, 3> origin;
		std::vector<std::uint64_t> positions;
		std::vector<unsigned int> tangent_frames;
		std::vector<std::array<float, 2>> lightmap_coords;
		std::vector<unsigned int> colors;
		std::vector<std::array<float, 2>> texture_coords;
		std::vector<unsigned short> vertex_list;
		std::vector<zonetool::t10::XSurfaceTriCluster> clusters;
		std::string packed_indices;
		unsigned int triangle_count;
		unsigned int layer_count;
	};

	struct lightmap_layout
	{
		unsigned int width;
		unsigned int height;
		bool grows_in_width;
		bool has_compressed_light;
		unsigned int index;
	};

	struct world_terrain
	{
		const GfxWorld* world;
		const StTerrain* asset;
		unsigned int zone;
		unsigned int first_surface;
		unsigned int first_material;
		lightmap_layout lightmap;
		std::vector<layer_blend> blends;
		std::vector<decal_material> decals;
		std::vector<surface> surfaces;
	};

	const world_terrain* find();
	void append_to_world(const world_terrain& terrain, const zone_offsets& offsets, zonetool::t10::GfxWorldData& data, utils::memory::allocator& allocator);
	void append_to_stream_tree(const world_terrain& terrain, zonetool::t10::GfxWorldShaders& tree, utils::memory::allocator& allocator);
	void append_to_zone(const world_terrain& terrain, const zonetool::t10::GfxLightGridChunkList& light_grid, zonetool::t10::GfxWorldTransientZone& zone,
		utils::memory::allocator& allocator);
	void scale_lightmap_coords(const world_terrain& terrain, unsigned int zone, char* vertex_data, unsigned int size);
	bool overlaps(const surface& surface, const Bounds& bounds);
	std::string append_to_tome(const world_terrain& terrain, const std::string& tome);
	void dump_materials(const world_terrain& terrain);
}
