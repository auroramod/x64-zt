#include <std_include.hpp>

#include "../include.hpp"
#include "pathdata.hpp"

namespace zonetool::iw8::converter::iw9::pathdata
{
	namespace
	{
		namespace target = zonetool::iw9;

		target::pathlink_s* convert_links(const pathnode_constant_t& node, utils::memory::allocator& allocator)
		{
			if (!node.Links || !node.totalLinkCount)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::pathlink_s>(node.totalLinkCount);
			for (auto i = 0u; i < node.totalLinkCount; i++)
			{
				result[i].fDist = node.Links[i].fDist;
				result[i].nodeNum = node.Links[i].nodeNum;
				result[i].unknown8[0] = node.Links[i].disconnectCount;
				result[i].unknown8[1] = node.Links[i].negotiationLink;
				result[i].unknown8[2] = node.Links[i].flags;
				std::memcpy(&result[i].unknown8[3], node.Links[i].ubBadPlaceCount, sizeof(node.Links[i].ubBadPlaceCount));
			}

			return result;
		}

		target::pathnode_t* convert_nodes(const pathnode_t* nodes, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!nodes || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::pathnode_t>(count);
			for (auto i = 0u; i < count; i++)
			{
				const auto& node = nodes[i].constant;
				auto& converted = result[i].constant;
				converted.spawnflags = node.spawnflags;
				converted.targetname = node.targetname;
				converted.script_linkName = node.script_linkName;
				converted.script_noteworthy = node.script_noteworthy;
				converted.target = node.target;
				converted.animscript = node.animscript;
				converted.animscriptfunc = node.animscriptfunc;
				converted.interactable = node.interactable;
				std::memcpy(&converted.vLocalOrigin, &node.vLocalOrigin, sizeof(converted.vLocalOrigin));
				std::memcpy(&converted.angles, &node.angles, sizeof(converted.angles));
				converted.parent.name = node.parent.name;
				converted.minUseDistSq = node.minUseDistSq;
				converted.overlapNode[0] = node.wOverlapNode[0] == 0xFFFF ? 0xFFFFFFFFu : node.wOverlapNode[0];
				converted.overlapNode[1] = node.wOverlapNode[1] == 0xFFFF ? 0xFFFFFFFFu : node.wOverlapNode[1];
				converted.tacpointRef.m_PointID = node.tacpointRef.m_PointID;
				converted.tacpointRef.m_GraphIDPlusOne = node.tacpointRef.m_GraphIDPlusOne;
				converted.Links = convert_links(node, allocator);
				converted.totalLinkCount = node.totalLinkCount;
				converted.type = node.type;
			}

			return result;
		}

		target::pathnode_tree_t* convert_tree_array(const pathnode_tree_t* trees, const int count, utils::memory::allocator& allocator)
		{
			if (!trees || count <= 0)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::pathnode_tree_t>(count);
			for (auto i = 0; i < count; i++)
			{
				result[i].axis = trees[i].axis;
				result[i].dist = trees[i].dist;
				if (trees[i].axis < 0)
				{
					result[i].u.s.nodeCount = trees[i].u.s.nodeCount;
					if (trees[i].u.s.nodes && trees[i].u.s.nodeCount > 0)
					{
						result[i].u.s.nodes = allocator.allocate_array<unsigned int>(trees[i].u.s.nodeCount);
						for (auto j = 0; j < trees[i].u.s.nodeCount; j++)
						{
							result[i].u.s.nodes[j] = trees[i].u.s.nodes[j];
						}
					}
				}
				else
				{
					for (auto c = 0; c < 2; c++)
					{
						result[i].u.child[c] = convert_tree_array(trees[i].u.child[c], 1, allocator);
					}
				}
			}

			return result;
		}
	}

	target::PathData* convert(PathData* asset, utils::memory::allocator& allocator)
	{
		const auto converted = allocator.allocate<target::PathData>();
		converted->name = target::xhash_named(map_name(asset->name));
		converted->nodeCount = asset->nodeCount;
		converted->nodes = convert_nodes(asset->nodes, asset->nodeCount, allocator);
		converted->parentIndexResolved = asset->parentIndexResolved;
		converted->version = std::max<unsigned short>(asset->version, 30);
		converted->nodeTreeCount = asset->nodeTreeCount;
		converted->nodeTree = convert_tree_array(asset->nodeTree, asset->nodeTreeCount, allocator);

		if (asset->dynamicNodeGroups && asset->dynamicNodeGroupCount > 0)
		{
			converted->dynamicNodeGroupCount = asset->dynamicNodeGroupCount;
			converted->dynamicNodeGroups = allocator.allocate_array<target::PathDynamicNodeGroup>(asset->dynamicNodeGroupCount);
			for (auto i = 0; i < asset->dynamicNodeGroupCount; i++)
			{
				converted->dynamicNodeGroups[i].unknown0 = asset->dynamicNodeGroups[i].parentIndex;
				converted->dynamicNodeGroups[i].nodeTreeCount = asset->dynamicNodeGroups[i].nodeTreeCount;
				converted->dynamicNodeGroups[i].nodeTree = convert_tree_array(asset->dynamicNodeGroups[i].nodeTree,
					asset->dynamicNodeGroups[i].nodeTreeCount, allocator);
			}
		}

		converted->fixedNodeCount = static_cast<unsigned int>(asset->fixedNodeCount);
		converted->maxDynamicSpawnedNodeCount = static_cast<unsigned int>(asset->maxDynamicSpawnedNodeCount);
		return converted;
	}

	void dump(PathData* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		target::path_data::dump(converted);
		add_csv_row("aipaths", map_name(asset->name));
	}
}
