#include <std_include.hpp>

#include "map.hpp"
#include "clipmap/havok_mesh.hpp"
#include "clipmap/triangle_tree.hpp"

#include <h1/assets/clipmap.hpp>
#include <h1/assets/physworld.hpp>

namespace zonetool::iw8::converter::h1::clipmap
{
	namespace
	{
		namespace target = zonetool::h1;

		constexpr std::array<target::materialSurfType_t, SURFACE_TYPE_COUNT> surface_types
		{
			target::SURF_TYPE_DEFAULT, target::SURF_TYPE_BARK, target::SURF_TYPE_BRICK, target::SURF_TYPE_CARPET,
			target::SURF_TYPE_CLOTH, target::SURF_TYPE_CONCRETE, target::SURF_TYPE_DIRT, target::SURF_TYPE_FLESH,
			target::SURF_TYPE_FOLIAGE_DEBRIS, target::SURF_TYPE_GLASS, target::SURF_TYPE_GRASS, target::SURF_TYPE_GRAVEL,
			target::SURF_TYPE_ICE, target::SURF_TYPE_METAL_SOLID, target::SURF_TYPE_METAL_GRATE, target::SURF_TYPE_MUD,
			target::SURF_TYPE_PAPER, target::SURF_TYPE_PLASTER, target::SURF_TYPE_ROCK, target::SURF_TYPE_SAND,
			target::SURF_TYPE_SNOW, target::SURF_TYPE_WATER_ANKLE, target::SURF_TYPE_WOOD_SOLID, target::SURF_TYPE_ASPHALT,
			target::SURF_TYPE_CERAMIC, target::SURF_TYPE_PLASTIC_SOLID, target::SURF_TYPE_RUBBER, target::SURF_TYPE_FRUIT,
			target::SURF_TYPE_PAINTEDMETAL, target::SURF_TYPE_RIOTSHIELD, target::SURF_TYPE_SLUSH, target::SURF_TYPE_ASPHALT_WET,
			target::SURF_TYPE_CARPET, target::SURF_TYPE_CARPET, target::SURF_TYPE_CONCRETE_WET, target::SURF_TYPE_CUSHION,
			target::SURF_TYPE_DEFAULT, target::SURF_TYPE_FOLIAGE_VEGETATION, target::SURF_TYPE_GLASS, target::SURF_TYPE_GLASS,
			target::SURF_TYPE_GLASS, target::SURF_TYPE_GRASS_TALL, target::SURF_TYPE_ICE, target::SURF_TYPE_METAL_THIN,
			target::SURF_TYPE_METAL_THIN, target::SURF_TYPE_CERAMIC, target::SURF_TYPE_METAL_SOLID, target::SURF_TYPE_FLESH,
			target::SURF_TYPE_PLASTER, target::SURF_TYPE_MUD, target::SURF_TYPE_WATER_KNEE, target::SURF_TYPE_WATER_WAIST,
			target::SURF_TYPE_WOOD_SOLID, target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT,
			target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT,
			target::SURF_TYPE_DIRT, target::SURF_TYPE_DIRT, target::SURF_TYPE_CONCRETE, target::SURF_TYPE_DEFAULT,
		};

		int convert_contents(const std::uint32_t contents)
		{
			constexpr std::pair<std::uint32_t, std::uint32_t> bits[]
			{
				{PHYSICS_CONTENTS_SOLID, target::CONTENTS_SOLID},
				{PHYSICS_CONTENTS_GLASS, target::CONTENTS_GLASS},
				{PHYSICS_CONTENTS_WATER, target::CONTENTS_WATER},
				{PHYSICS_CONTENTS_MISSILECLIP, target::CONTENTS_MISSILECLIP},
				{PHYSICS_CONTENTS_VEHICLECLIP, target::CONTENTS_VEHICLECLIP},
				{PHYSICS_CONTENTS_ITEMCLIP, target::CONTENTS_ITEMCLIP},
				{PHYSICS_CONTENTS_AINOSIGHT, target::CONTENTS_AI_NOSIGHT},
				{PHYSICS_CONTENTS_CLIPSHOT, target::CONTENTS_CLIPSHOT},
				{PHYSICS_CONTENTS_PLAYERCLIP, target::CONTENTS_PLAYERCLIP},
				{PHYSICS_CONTENTS_AICLIP, target::CONTENTS_MONSTERCLIP},
				{PHYSICS_CONTENTS_MANTLE, target::CONTENTS_MANTLE},
			};

			auto result = 0u;
			for (const auto& [from, to] : bits)
			{
				result |= contents & from ? to : 0;
			}

			return static_cast<int>(result);
		}

		int convert_surface_flags(const std::uint32_t flags)
		{
			constexpr std::pair<std::uint32_t, std::uint32_t> bits[]
			{
				{SURFACE_FLAG_SKY, target::SURF_FLAG_SKY},
				{SURFACE_FLAG_LADDER, target::SURF_FLAG_LADDER},
				{SURFACE_FLAG_NOIMPACT, target::SURF_FLAG_NOIMPACT},
				{SURFACE_FLAG_NODRAW, target::SURF_FLAG_NODRAW},
				{SURFACE_FLAG_NOPENETRATE, target::SURF_FLAG_NOPENETRATE},
				{SURFACE_FLAG_STAIRS, target::SURF_FLAG_STAIRS},
			};

			auto result = static_cast<std::uint32_t>(surface_types[(flags >> 19) & 0x3F]) << 20;
			for (const auto& [from, to] : bits)
			{
				result |= flags & from ? to : 0;
			}

			return static_cast<int>(result);
		}

		class builder
		{
		public:
			explicit builder(const map::source& source)
				: source_(source)
			{
			}

			void run()
			{
				const auto* clip_map = this->source_.clip_map;
				const auto world = read_shape_list({clip_map->havokWorldShapeData, clip_map->havokWorldShapeDataSize});
				auto& shape = this->shapes_.emplace_back();
				for (const auto& mesh : world)
				{
					this->add_mesh(shape, mesh);
				}

				this->write();
			}

		private:
			const map::source& source_;
			utils::memory::allocator allocator_;
			std::vector<collision_material> materials_;
			std::vector<collision_shape> shapes_;

			std::uint16_t get_material(const source_tag& tag, const int contents)
			{
				const collision_material material{contents, convert_surface_flags(tag.surface_flags)};
				const auto entry = std::ranges::find(this->materials_, material);
				if (entry == this->materials_.end())
				{
					this->materials_.push_back(material);
					return static_cast<std::uint16_t>(this->materials_.size() - 1);
				}

				return static_cast<std::uint16_t>(entry - this->materials_.begin());
			}

			void add_mesh(collision_shape& shape, const source_mesh& mesh)
			{
				auto dropped = 0u;
				for (const auto& triangle : mesh.triangles)
				{
					if (const auto contents = convert_contents(triangle.tag.contents))
					{
						shape.triangles.push_back({triangle.verts, this->get_material(triangle.tag, contents)});
					}
					else
					{
						dropped++;
					}
				}

				for (const auto& hull : mesh.hulls)
				{
					const auto contents = convert_contents(hull.tag.contents);
					if (!contents)
					{
						dropped++;
						continue;
					}

					const auto material = this->get_material(hull.tag, contents);
					if (auto brush = make_brush(hull.points))
					{
						brush->contents = contents;
						brush->material = material;
						shape.brushes.push_back(std::move(*brush));
						continue;
					}

					for (const auto& verts : triangulate_hull(hull.points))
					{
						shape.triangles.push_back({verts, material});
					}
				}

				box bounds;
				for (const auto& triangle : shape.triangles)
				{
					bounds.include(triangle_bounds(triangle));
				}
				for (const auto& brush : shape.brushes)
				{
					bounds.include(brush.bounds);
				}
				ZONETOOL_INFO("Collision mesh: %zu triangles, %zu hulls, %u without contents in H1, bounds %.0f %.0f %.0f to %.0f %.0f %.0f", mesh.triangles.size(),
					mesh.hulls.size(), dropped, bounds.min[0], bounds.min[1], bounds.min[2], bounds.max[0], bounds.max[1], bounds.max[2]);
			}

			static void set_leaf(target::cLeaf_t& leaf, const collision_roots& roots, const brush_tree& brushes)
			{
				leaf.firstCollAabbIndex = static_cast<decltype(leaf.firstCollAabbIndex)>(roots.first);
				leaf.collAabbCount = static_cast<decltype(leaf.collAabbCount)>(roots.count);
				leaf.brushContents = brushes.contents;
				leaf.terrainContents = roots.contents;
				leaf.leafBrushNode = brushes.root;
				auto bounds = brushes.bounds;
				if (!roots.bounds.empty())
				{
					bounds.include(roots.bounds);
				}
				if (!bounds.empty())
				{
					set_bounds(leaf.bounds, bounds);
				}
			}

			void write_materials(target::ClipInfo& info)
			{
				info.numMaterials = static_cast<unsigned int>(this->materials_.size());
				info.materials = this->allocator_.allocate_array<target::ClipMaterial>(this->materials_.size());
				for (auto i = 0u; i < this->materials_.size(); i++)
				{
					info.materials[i].name = this->allocator_.duplicate_string(std::format("iw8_collision_{}", i));
					info.materials[i].contents = this->materials_[i].contents;
					info.materials[i].surfaceFlags = this->materials_[i].surface_flags;
				}
			}

			void write_brush_models(target::clipMap_t* asset, const collision_roots& roots, const brush_tree& brushes)
			{
				const auto* ents = this->source_.map_ents;
				asset->numSubModels = std::max(1u, ents ? ents->numSubModels : 0u);
				asset->cmodels = this->allocator_.allocate_array<target::cmodel_t>(asset->numSubModels);
				auto world_bounds = roots.bounds;
				world_bounds.include(brushes.bounds);
				set_bounds(asset->cmodels[0].bounds, world_bounds);
				asset->cmodels[0].radius = length(world_bounds.max - world_bounds.min) * 0.5f;
				for (auto i = 1u; i < asset->numSubModels; i++) // TODO: convert the shapes of the brush models
				{
					const auto& source = ents->cmodels[i];
					asset->cmodels[i].bounds = std::bit_cast<target::Bounds>(source.bounds);
					asset->cmodels[i].radius = source.radius;
				}
			}

			void write()
			{
				auto* asset = this->allocator_.allocate<target::clipMap_t>();
				asset->name = this->allocator_.duplicate_string(map::get_bsp_name());
				asset->isInUse = 1;
				asset->pInfo = &asset->info;
				asset->checksum = this->source_.clip_map->checksum;
				asset->mapEnts = this->allocator_.allocate<target::MapEnts>();
				asset->mapEnts->name = asset->name;

				auto& info = asset->info;
				this->write_materials(info);
				write_static_models({}, info, this->allocator_);
				triangle_tree tree(this->materials_);
				brush_writer brushes;
				const auto world_roots = tree.add(this->shapes_[0].triangles);
				const auto world_brushes = brushes.add(this->shapes_[0].brushes);
				if (!tree.has_addressable_verts())
				{
					throw std::runtime_error(std::format("{} collision vertices exceed the H1 vertex segment range", tree.vert_count()));
				}

				tree.write(info, this->allocator_);
				brushes.write(info, this->allocator_);
				asset->numNodes = 1;
				asset->nodes = this->allocator_.allocate<target::cNode_t>();
				asset->nodes->plane = info.planes;
				std::ranges::fill(asset->nodes->children, static_cast<short>(-2)); // leaf 1
				asset->numLeafs = 2;
				asset->leafs = this->allocator_.allocate_array<target::cLeaf_t>(asset->numLeafs);
				set_leaf(asset->leafs[1], world_roots, world_brushes);
				this->write_brush_models(asset, world_roots, world_brushes);

				asset->stageCount = 1;
				asset->stages = this->allocator_.allocate<target::Stage>();
				asset->stages->name = "stage 0";
				asset->stages->triggerIndex = 1024;
				asset->stages->sunPrimaryLightIndex = 1;
				asset->stages->radiometricScale = 0.001f;
				target::clip_map::dump(asset);
				add_csv_row("col_map_mp", asset->name);
				ZONETOOL_INFO("Collision: %u brushes, %d triangles, %zu verts, %u materials", info.bCollisionData.numBrushes, info.pCollisionData.triCount,
					tree.vert_count(), info.numMaterials);

				const auto entities = map::get_entity_text(this->source_);
				auto* physics = target::phys_world::generate(asset, entities.data(), this->allocator_);
				target::phys_world::dump(physics);
				add_csv_row("phys_worldmap", physics->name);
			}
		};
	}
}

namespace zonetool::iw8::converter::h1::map
{
	void dump_collision(const source& map)
	{
		clipmap::builder(map).run();
	}
}
