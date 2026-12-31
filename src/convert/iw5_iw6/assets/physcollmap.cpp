#include <std_include.hpp>
#include "../include.hpp"
#include "physcollmap.hpp"

#include <iw6/assets/physcollmap.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace physcollmap
	{
		namespace
		{
			template <std::size_t N>
			void copy_floats(float (&target)[N], const float (&source)[N])
			{
				std::ranges::copy(source, target);
			}

			void convert_bounds(const Bounds& source, zonetool::iw6::Bounds& target)
			{
				copy_floats(target.midPoint, source.midPoint);
				copy_floats(target.halfSize, source.halfSize);
			}

			void convert_plane(const cplane_s& source, zonetool::iw6::cplane_s& target)
			{
				copy_floats(target.normal, source.normal);
				target.dist = source.dist;
				target.type = source.type;
			}

			zonetool::iw6::cbrushside_t* convert_sides(const cbrushWrapper_t& brush, utils::memory::allocator& allocator)
			{
				const auto sides = brush.sides.get();
				if (!sides)
				{
					return nullptr;
				}

				const auto new_sides = allocator.allocate_array<zonetool::iw6::cbrushside_t>(brush.numsides);
				for (auto i = 0; i < brush.numsides; i++)
				{
					if (const auto plane = sides[i].plane.get())
					{
						new_sides[i].plane = allocator.allocate<zonetool::iw6::cplane_s>();
						convert_plane(*plane, *new_sides[i].plane);
					}

					new_sides[i].materialNum = sides[i].materialNum;
					new_sides[i].firstAdjacentSideOffset = sides[i].firstAdjacentSideOffset;
					new_sides[i].edgeCount = sides[i].edgeCount;
				}
				return new_sides;
			}

			zonetool::iw6::BrushWrapper* convert_brush(const BrushWrapper* asset, utils::memory::allocator& allocator)
			{
				if (!asset)
				{
					return nullptr;
				}

				const auto new_asset = allocator.allocate<zonetool::iw6::BrushWrapper>();
				convert_bounds(asset->bounds, new_asset->bounds);

				new_asset->brush.numsides = asset->brush.numsides;
				new_asset->brush.glassPieceIndex = asset->brush.glassPieceIndex;
				new_asset->brush.sides = convert_sides(asset->brush, allocator);
				for (auto i = 0; i < 2; i++)
				{
					std::ranges::copy(asset->brush.axialMaterialNum[i], new_asset->brush.axialMaterialNum[i]);
					std::ranges::copy(asset->brush.firstAdjacentSideOffsets[i], new_asset->brush.firstAdjacentSideOffsets[i]);
					std::ranges::copy(asset->brush.edgeCount[i], new_asset->brush.edgeCount[i]);
				}

				new_asset->totalEdgeCount = asset->totalEdgeCount;
				if (const auto edges = asset->brush.baseAdjacentSide.get())
				{
					new_asset->brush.baseAdjacentSide = allocator.allocate_array<zonetool::iw6::cbrushedge_t>(asset->totalEdgeCount);
					std::copy_n(edges, asset->totalEdgeCount, new_asset->brush.baseAdjacentSide);
				}

				if (const auto planes = asset->planes.get())
				{
					new_asset->planes = allocator.allocate_array<zonetool::iw6::cplane_s>(asset->brush.numsides);
					for (auto i = 0; i < asset->brush.numsides; i++)
					{
						convert_plane(planes[i], new_asset->planes[i]);
					}
				}

				return new_asset;
			}
		}

		zonetool::iw6::PhysCollmap* convert(PhysCollmap* asset, utils::memory::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw6::PhysCollmap>();
			new_asset->name = asset->name.get();

			if (const auto geoms = asset->geoms.get())
			{
				new_asset->count = asset->count;
				new_asset->geoms = allocator.allocate_array<zonetool::iw6::PhysGeomInfo>(asset->count);
				for (auto i = 0u; i < asset->count; i++)
				{
					new_asset->geoms[i].brushWrapper = convert_brush(geoms[i].brushWrapper.get(), allocator);
					new_asset->geoms[i].type = geoms[i].type;
					for (auto j = 0; j < 3; j++)
					{
						copy_floats(new_asset->geoms[i].orientation[j], geoms[i].orientation[j]);
					}
					convert_bounds(geoms[i].bounds, new_asset->geoms[i].bounds);
				}
			}

			copy_floats(new_asset->mass.centerOfMass, asset->mass.centerOfMass);
			copy_floats(new_asset->mass.momentsOfInertia, asset->mass.momentsOfInertia);
			copy_floats(new_asset->mass.productsOfInertia, asset->mass.productsOfInertia);
			convert_bounds(asset->bounds, new_asset->bounds);

			return new_asset;
		}

		void dump(PhysCollmap* asset)
		{
			utils::memory::allocator allocator;
			const auto converted_asset = convert(asset, allocator);
			zonetool::iw6::phys_collmap::dump(converted_asset);
		}
	}
}
