#include <std_include.hpp>
#include "tacgraph.hpp"

namespace zonetool::t10::converter::sat::tacgraph
{
	namespace
	{
		target::tacpoint_t* convert_points(const tacpoint_t* points, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!points || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::tacpoint_t>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i].m_Pos[0] = points[i].m_Pos[0];
				result[i].m_Pos[1] = points[i].m_Pos[1];
				result[i].m_Pos[2] = points[i].m_Pos[2];
				result[i].m_VerticalClearance = points[i].m_VerticalClearance;
				result[i].m_GraphIdx = points[i].m_GraphIdx;
				result[i].m_Type = points[i].m_Type;
				result[i].m_ZoneIdx = points[i].m_ZoneIdx;
				result[i].m_Flags = points[i].m_Flags;
				result[i].m_SearchNext = points[i].m_SearchNext;
				result[i].m_SearchPrev = points[i].m_SearchPrev;
			}

			return result;
		}

		void convert_graph(const TacticalGraph& source, target::TacticalGraph& result, utils::memory::allocator& allocator)
		{
			result.m_NumPoints = source.m_NumPoints;
			result.m_Points = convert_points(source.m_Points, source.m_NumPoints, allocator);
			result.m_VisGraph = same_layout<target::TacVisGraph>(source.m_VisGraph);
			result.m_VisGraphCompressed = same_layout<target::TacVisGraphCompressed>(source.m_VisGraphCompressed);
			result.m_SearchNodes = same_layout<target::tacpoint_search_node_t>(source.m_SearchNodes);
			result.m_NumSearchNodes = source.m_NumSearchNodes;
			result.name = source.name;
			result.unknown30 = source.unknown30;
			result.entNum = source.entNum;
			result.disabled = source.disabled;
			result.unknown39 = static_cast<unsigned char>(source.unknown39[0]);
			result.unknown3A = 0;
			result.unknown40Size = source.unknown40Size;
			result.unknown40 = source.unknown40;
			result.m_NumExposureLists = source.m_NumExposureLists;
			result.m_ExposureLists = same_layout<target::TacExposureChunkList>(source.m_ExposureLists);
			copy_field(result.unknown58, source.unknown58);
		}
	}

	void dump(TacticalGraphData* asset)
	{
		utils::memory::allocator allocator;
		target::TacticalGraphData converted{};
		copy_field(converted.name, asset->name);
		converted.m_NumTacGraphs = asset->m_NumTacGraphs;
		if (asset->m_TacGraphs && asset->m_NumTacGraphs > 0)
		{
			converted.m_TacGraphs = allocator.allocate_array<target::TacticalGraph>(asset->m_NumTacGraphs);
			for (auto i = 0; i < asset->m_NumTacGraphs; i++)
			{
				convert_graph(asset->m_TacGraphs[i], converted.m_TacGraphs[i], allocator);
			}
		}

		dump_target<target::tactical_graph>(target::ASSET_TYPE_TACGRAPH, &converted);
	}
}
