#include <std_include.hpp>

#include "../include.hpp"
#include "clipmap.hpp"
#include "mapents.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace mapents
	{
		namespace
		{
			std::string convert_trigger_models(std::string text)
			{
				static const std::regex class_expr(R"("classname"\s+"trigger_)");
				static const std::regex model_expr(R"("model"\s+"\*)");

				for (std::size_t begin = 0, end = text.find('}'); end != std::string::npos; begin = end, end = text.find('}', end + 1))
				{
					const auto entity = text.substr(begin, end - begin);

					std::smatch model;
					if (std::regex_search(entity, class_expr) && std::regex_search(entity, model, model_expr))
					{
						text[begin + model.position() + model.length() - 1] = '?';
					}
				}

				return text;
			}

			std::string write_crate_entities(const zonetool::iw3::clipMap_t* clip_map)
			{
				const auto& world = clip_map->cmodels[0];
				const auto origin = std::format("{} {} {}", std::lround((world.mins[0] + world.maxs[0]) * 0.5f),
					std::lround((world.mins[1] + world.maxs[1]) * 0.5f), std::lround(world.mins[2]) - 512);

				return std::format("\n{{\n\"classname\" \"script_origin\"\n\"targetname\" \"care_package\"\n\"target\" \"care_package_collision\"\n\"origin\" \"{}\"\n}}\n"
					"{{\n\"classname\" \"script_brushmodel\"\n\"script_gameobjectname\" \"airdrop_pallet\"\n\"targetname\" \"care_package_collision\"\n"
					"\"origin\" \"{}\"\n\"model\" \"*{}\"\n}}\n", origin, origin, clip_map->numSubModels);
			}

			zonetool::iw4::TriggerSlab convert_side(const zonetool::iw3::cplane_s& plane, const zonetool::iw3::cbrush_t& brush)
			{
				auto low = 0.0f;
				for (auto axis = 0; axis < 3; axis++)
				{
					low += plane.normal[axis] * (plane.normal[axis] < 0.0f ? brush.maxs[axis] : brush.mins[axis]);
				}

				zonetool::iw4::TriggerSlab slab{};
				std::memcpy(slab.dir, plane.normal, sizeof(slab.dir));
				slab.midPoint = (plane.dist + low) * 0.5f;
				slab.halfSize = (plane.dist - low) * 0.5f;
				return slab;
			}

			void add_brush_hulls(const zonetool::iw3::clipMap_t* clip_map, const int node_index,
				std::vector<zonetool::iw4::TriggerHull>& hulls, std::vector<zonetool::iw4::TriggerSlab>& slabs)
			{
				const auto& node = clip_map->leafbrushNodes[node_index];
				if (node.leafBrushCount <= 0)
				{
					if (node.leafBrushCount < 0)
					{
						add_brush_hulls(clip_map, node_index + 1, hulls, slabs);
					}

					for (const auto offset : node.data.children.childOffset)
					{
						add_brush_hulls(clip_map, node_index + offset, hulls, slabs);
					}

					return;
				}

				for (auto i = 0; i < node.leafBrushCount; i++)
				{
					const auto& brush = clip_map->brushes[node.data.leaf.brushes[i]];

					zonetool::iw4::TriggerHull hull{};
					clipmap::compute_bounds(hull.bounds, brush.mins, brush.maxs);
					hull.contents = brush.contents;
					hull.slabCount = static_cast<unsigned short>(brush.numsides);
					hull.firstSlab = static_cast<unsigned short>(slabs.size());
					hulls.emplace_back(hull);

					for (auto side = 0u; side < brush.numsides; side++)
					{
						slabs.emplace_back(convert_side(*brush.sides[side].plane.get(), brush));
					}
				}
			}

			void add_triggers(zonetool::iw4::MapTriggers& triggers, const zonetool::iw3::clipMap_t* clip_map, x86::allocator& allocator)
			{
				std::vector<zonetool::iw4::TriggerHull> hulls;
				std::vector<zonetool::iw4::TriggerSlab> slabs;

				const auto models = allocator.allocate<zonetool::iw4::TriggerModel>(clip_map->numSubModels);
				for (auto i = 0u; i < clip_map->numSubModels; i++)
				{
					const auto& cmodel = clip_map->cmodels[i];
					models[i].contents = cmodel.leaf.brushContents | cmodel.leaf.terrainContents;
					models[i].firstHull = static_cast<unsigned short>(hulls.size());

					if (i && cmodel.leaf.leafBrushNode)
					{
						add_brush_hulls(clip_map, cmodel.leaf.leafBrushNode, hulls, slabs);
					}
					else
					{
						zonetool::iw4::TriggerHull hull{};
						clipmap::compute_bounds(hull.bounds, cmodel.mins, cmodel.maxs);
						hull.contents = models[i].contents;
						hulls.emplace_back(hull);
					}

					models[i].hullCount = static_cast<unsigned short>(hulls.size() - models[i].firstHull);
				}

				triggers.count = static_cast<int>(clip_map->numSubModels);
				triggers.models = models;

				const auto hull_array = allocator.allocate<zonetool::iw4::TriggerHull>(hulls.size());
				std::ranges::copy(hulls, hull_array);
				triggers.hullCount = static_cast<int>(hulls.size());
				triggers.hulls = hull_array;

				const auto slab_array = allocator.allocate<zonetool::iw4::TriggerSlab>(slabs.size());
				std::ranges::copy(slabs, slab_array);
				triggers.slabCount = static_cast<int>(slabs.size());
				triggers.slabs = slab_array;
			}
		}

		zonetool::iw4::MapEnts* convert(zonetool::iw3::MapEnts* asset, const zonetool::iw3::clipMap_t* clip_map, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::MapEnts>();

			COPY_POINTER_RAW(name);
			auto entities = convert_trigger_models(asset->entityString.get());

			if (clip_map)
			{
				if (clipmap::needs_crate_model(clip_map->name.get()))
				{
					entities += write_crate_entities(clip_map);
				}

				add_triggers(new_asset->trigger, clip_map, allocator);
			}
			else
			{
				ZONETOOL_WARNING("map_ents \"%s\": the clip map is not loaded, the triggers have no shapes", asset->name.get());
			}

			new_asset->entityString = allocator.duplicate_string(entities);
			new_asset->numEntityChars = static_cast<int>(entities.size() + 1);

			return new_asset;
		}
	}
}
