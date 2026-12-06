#include <std_include.hpp>

#include "../include.hpp"
#include "xmodel.hpp"

#include <iw7/assets/xmodel.hpp>
#include <iw7/assets/physics_asset.hpp>
#include <iw7/common/clip_collision.hpp>
#include <iw7/common/model_physics.hpp>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace xmodel
		{
			namespace
			{
				namespace target = zonetool::iw7;

				constexpr target::SurfaceFlags surface_types[SURF_TYPE_COUNT] =
				{
					target::SURFACE_FLAG_NONE,
					target::SURFACE_FLAG_BARK,
					target::SURFACE_FLAG_BRICK,
					target::SURFACE_FLAG_CARPET_SOLID,
					target::SURFACE_FLAG_CLOTH,
					target::SURFACE_FLAG_CONCRETE_DRY,
					target::SURFACE_FLAG_DIRT,
					target::SURFACE_FLAG_FLESH,
					target::SURFACE_FLAG_FOLIAGE_DRY,
					target::SURFACE_FLAG_GLASS_PANE,
					target::SURFACE_FLAG_GRASS_SHORT,
					target::SURFACE_FLAG_GRAVEL,
					target::SURFACE_FLAG_ICE_SOLID,
					target::SURFACE_FLAG_METAL_THICK,
					target::SURFACE_FLAG_METAL_GRATE,
					target::SURFACE_FLAG_MUD,
					target::SURFACE_FLAG_PAPER,
					target::SURFACE_FLAG_PLASTER,
					target::SURFACE_FLAG_ROCK,
					target::SURFACE_FLAG_SAND,
					target::SURFACE_FLAG_SNOW,
					target::SURFACE_FLAG_WATER_WAIST,
					target::SURFACE_FLAG_WOOD_SOLID,
					target::SURFACE_FLAG_ASPHALT_DRY,
					target::SURFACE_FLAG_CERAMIC,
					target::SURFACE_FLAG_PLASTIC,
					target::SURFACE_FLAG_RUBBER,
					target::SURFACE_FLAG_FRUIT,
					target::SURFACE_FLAG_METAL_PAINTED,
					target::SURFACE_FLAG_RIOTSHIELD,
					target::SURFACE_FLAG_SLUSH,
					target::SURFACE_FLAG_ASPHALT_WET,
					target::SURFACE_FLAG_ASPHALT_DRY,
					target::SURFACE_FLAG_CONCRETE_WET,
					target::SURFACE_FLAG_CONCRETE_DRY,
					target::SURFACE_FLAG_FOLIAGE_DRY,
					target::SURFACE_FLAG_FOLIAGE_DRY,
					target::SURFACE_FLAG_GRASS_TALL,
					target::SURFACE_FLAG_METAL_THIN,
					target::SURFACE_FLAG_METAL_THIN,
					target::SURFACE_FLAG_METAL_THIN,
					target::SURFACE_FLAG_METAL_THICK,
					target::SURFACE_FLAG_METAL_THIN,
					target::SURFACE_FLAG_PLASTIC,
					target::SURFACE_FLAG_PLASTIC,
					target::SURFACE_FLAG_ROCK,
					target::SURFACE_FLAG_ROCK,
					target::SURFACE_FLAG_WATER,
					target::SURFACE_FLAG_WATER_KNEE,
					target::SURFACE_FLAG_WOOD_SOLID,
					target::SURFACE_FLAG_WOOD_SOLID,
					target::SURFACE_FLAG_WOOD_SOLID,
					target::SURFACE_FLAG_CUSHION,
				};

				bool collision_triangle(const XSurface& surface, const Face& face, float (&corners)[3][3])
				{
					const unsigned short indices[3] = {face.v1, face.v3, face.v2};
					for (auto c = 0; c < 3; c++)
					{
						if (indices[c] >= surface.vertCount)
						{
							return false;
						}

						std::memcpy(corners[c], surface.verts0.packedVerts0[indices[c]].xyz, sizeof(corners[c]));
					}

					return true;
				}

				target::havok::builder::mesh_input collision_mesh(XModel* asset, const float model_scale)
				{
					target::havok::builder::mesh_input mesh{};
					if (!asset->collSurfs || asset->numCollSurfs == 0 || asset->collLod < 0 || asset->collLod >= asset->numLods)
					{
						return mesh;
					}

					const auto surfaces = asset->lodInfo[asset->collLod].modelSurfs;
					if (!surfaces || !surfaces->surfs)
					{
						return mesh;
					}

					auto coll_surf_index = 0u;
					for (auto s = 0; s < surfaces->numsurfs; s++)
					{
						const auto& surface = surfaces->surfs[s];
						for (auto r = 0; r < surface.rigidVertListCount; r++, coll_surf_index++)
						{
							if (coll_surf_index >= asset->numCollSurfs || !surface.rigidVertLists || !surface.triIndices || !surface.verts0.verts0)
							{
								continue;
							}

							const auto& coll_surf = asset->collSurfs[coll_surf_index];
							if ((coll_surf.contents & ~0x2) == 0)
							{
								continue;
							}

							const auto iw7_flags = convert_surface_flags(coll_surf.surfFlags);
							const auto material_crc = target::clip_collision::material_crc(static_cast<std::uint32_t>(iw7_flags));
							const auto user_data = static_cast<std::uint64_t>(static_cast<std::uint32_t>(iw7_flags));

							const auto& list = surface.rigidVertLists[r];
							for (auto t = 0; t < list.triCount; t++)
							{
								const auto face_index = list.triOffset + t;
								if (face_index >= surface.triCount)
								{
									break;
								}

								float corners[3][3];
								if (collision_triangle(surface, surface.triIndices[face_index], corners))
								{
									target::model_physics::add_triangle(mesh, corners, nullptr, coll_surf.contents, material_crc,
										static_cast<unsigned short>(coll_surf_index), user_data, model_scale);
								}
							}
						}
					}

					return mesh;
				}
			}

			int convert_surface_flags(const int flags)
			{
				const auto type = (static_cast<unsigned int>(flags) >> 20) & 0x3Fu;
				int result = surface_types[type < std::size(surface_types) ? type : 0];

				const auto convert = [&](const unsigned int from, const unsigned int to)
				{
					if (from != 0 && (static_cast<unsigned int>(flags) & from) == from)
					{
						result |= static_cast<int>(to);
					}
				};

#define CONVERT_FLAG(__name__) convert(SURF_FLAG_##__name__, target::SURFACE_FLAG_##__name__)
				CONVERT_FLAG(NONSOLID);
				CONVERT_FLAG(PORTAL);
				CONVERT_FLAG(SKY);
				CONVERT_FLAG(NOCASTSHADOW);
				CONVERT_FLAG(SLICK);
				CONVERT_FLAG(NOIMPACT);
				CONVERT_FLAG(NOMARKS);
				CONVERT_FLAG(NOPENETRATE);
				CONVERT_FLAG(LADDER);
				CONVERT_FLAG(NODAMAGE);
				CONVERT_FLAG(MANTLEON);
				CONVERT_FLAG(MANTLEOVER);
				CONVERT_FLAG(STAIRS);
				CONVERT_FLAG(SOFT);
				CONVERT_FLAG(NOSTEPS);
				CONVERT_FLAG(NODRAW);
				CONVERT_FLAG(NOLIGHTMAP);
				CONVERT_FLAG(NODLIGHT);
#undef CONVERT_FLAG

				return result;
			}

			std::vector<target::havok::builder::triangle> collision_triangles(XModel* asset)
			{
				return collision_mesh(asset, 1.0f).triangles;
			}

			zonetool::iw7::XModel* convert(zonetool::h1::XModel* asset, utils::memory::allocator& allocator)
			{
				const auto new_asset = allocator.allocate<zonetool::iw7::XModel>();

				COPY_VALUE(name);

				new_asset->hasLods = asset->numLods ? 1 : 0;
				new_asset->maxLoadedLod = 0;
				COPY_VALUE(numLods);
				COPY_VALUE(collLod);
				new_asset->shadowCutoffLod = 6; // iw5->iw7 sentinel; 0xFF caused models to fade out
				new_asset->characterCollBoundsType = 1; // CharCollBoundsType_Human

				new_asset->flags = asset->flags;

				COPY_VALUE(numBones);
				COPY_VALUE(numRootBones);
				new_asset->numReactiveMotionParts = asset->numReactiveMotionParts;
				new_asset->numsurfs = asset->numsurfs;

				COPY_VALUE(scale);

				COPY_VALUE(numCollSurfs);
				new_asset->collSurfs = allocator.allocate_array<zonetool::iw7::XModelCollSurf_s>(asset->numCollSurfs);
				for (auto i = 0; i < asset->numCollSurfs; i++)
				{
					memcpy(&new_asset->collSurfs[i].bounds, &asset->collSurfs[i].bounds, sizeof(float[2][3]));

					new_asset->collSurfs[i].boneIdx = asset->collSurfs[i].boneIdx;
					new_asset->collSurfs[i].contents = asset->collSurfs[i].contents;
					new_asset->collSurfs[i].surfFlags = convert_surface_flags(asset->collSurfs[i].surfFlags);
				}

				COPY_VALUE(contents);
				COPY_VALUE(radius);
				COPY_VALUE_CAST(bounds);
				COPY_VALUE(memUsage);

				COPY_ARR(noScalePartBits);

				REINTERPRET_CAST_SAFE(boneNames);
				REINTERPRET_CAST_SAFE(parentList);
				REINTERPRET_CAST_SAFE(tagAngles);
				REINTERPRET_CAST_SAFE(tagPositions);
				REINTERPRET_CAST_SAFE(partClassification);
				REINTERPRET_CAST_SAFE(baseMat);
				REINTERPRET_CAST_SAFE(reactiveMotionParts);
				REINTERPRET_CAST_SAFE(reactiveMotionTweaks);

				new_asset->materialHandles = allocator.allocate_array<zonetool::iw7::Material*>(asset->numsurfs);
				for (auto i = 0; i < asset->numsurfs; i++)
				{
					if (asset->materialHandles[i])
					{
						const auto material = allocator.allocate<zonetool::iw7::Material>();
						material->name = asset->materialHandles[i]->name;
						new_asset->materialHandles[i] = material;
					}
				}

				for (auto i = 0; i < 6; i++)
				{
					std::memset(&new_asset->lodInfo[i], 0, sizeof(new_asset->lodInfo[i]));
					new_asset->lodInfo[i].dist = 1000000.0f;
				}

				for (auto i = 0; i < asset->numLods; i++)
				{
					new_asset->lodInfo[i].dist = asset->lodInfo[i].dist;
					new_asset->lodInfo[i].numsurfs = asset->lodInfo[i].numsurfs;
					new_asset->lodInfo[i].surfIndex = asset->lodInfo[i].surfIndex;
					new_asset->lodInfo[i].modelSurfs = allocator.allocate<zonetool::iw7::XModelSurfs>();
					new_asset->lodInfo[i].modelSurfs->name = allocator.duplicate_string(asset->lodInfo[i].modelSurfs->name);
					std::memcpy(new_asset->lodInfo[i].partBits, asset->lodInfo[i].partBits, sizeof(new_asset->lodInfo[i].partBits));

					new_asset->lodInfo[i].subdivLodValidMask = asset->lodInfo[i].subdivLodValidMask;
					new_asset->lodInfo[i].flags = asset->lodInfo[i].flags;
				}

				if (asset->numLods > 0 && asset->radius >= 60.0f)
				{
					auto& last_lod = new_asset->lodInfo[asset->numLods - 1];
					if (last_lod.dist > 0.0f && last_lod.dist < 16000.0f)
					{
						last_lod.dist = 16000.0f;
					}
				}

				REINTERPRET_CAST_SAFE(boneInfo);

				//new_asset->invHighMipRadius = allocator.allocate_array<unsigned short>(asset->numsurfs);
				//for (unsigned char i = 0; i < asset->numsurfs; i++)
				//{
				//	new_asset->invHighMipRadius[i] = 0xFFFF;
				//}
				REINTERPRET_CAST_SAFE(invHighMipRadius);

				const auto mesh = collision_mesh(asset, 0.03125f);
				new_asset->physicsAsset = target::model_physics::static_physics_asset(asset->name, mesh, allocator);
				const auto root_bone = asset->numBones > 0 && asset->boneNames ? SL_ConvertToString(asset->boneNames[0]) : nullptr;
				target::model_physics::add_physics_lod(new_asset, root_bone, mesh, allocator);
				new_asset->physicsFXShape = nullptr;

				new_asset->unknownIndex = 0xFF;
				new_asset->unknownIndex2 = 0xFF;

				return new_asset;
			}

			void dump(zonetool::h1::XModel* asset)
			{
				utils::memory::allocator allocator;
				const auto converted_asset = convert(asset, allocator);
				zonetool::iw7::xmodel::dump(converted_asset);

				if (converted_asset->physicsAsset)
				{
					zonetool::iw7::physics_asset::dump(converted_asset->physicsAsset);
				}
			}
		}
	}
}
