#include <std_include.hpp>

#include "../include.hpp"
#include "tacticalgraph.hpp"

namespace zonetool::iw8::converter::iw9::tacticalgraph
{
	namespace
	{
		namespace target = zonetool::iw9;

		constexpr int entity_num_none = 0x7FF;

		int convert_point_index(const unsigned short index)
		{
			return index == 0xFFFF ? -1 : static_cast<int>(index);
		}

		void convert_search_node(const tacpoint_search_node_t& source, target::tacpoint_search_node_t& result,
			utils::memory::allocator& allocator)
		{
			result.m_MidPoint[0] = source.m_MidPoint[0];
			result.m_MidPoint[1] = source.m_MidPoint[1];
			result.m_HalfSize[0] = source.m_HalfSize[0];
			result.m_HalfSize[1] = source.m_HalfSize[1];
			result.m_PointListRoot = convert_point_index(source.m_PointListRoot);

			if (source.m_ChildNodes)
			{
				result.m_ChildNodes = allocator.allocate_array<target::tacpoint_search_node_t*>(4);
				for (auto i = 0; i < 4; i++)
				{
					if (source.m_ChildNodes[i])
					{
						result.m_ChildNodes[i] = allocator.allocate<target::tacpoint_search_node_t>();
						convert_search_node(*source.m_ChildNodes[i], *result.m_ChildNodes[i], allocator);
					}
				}
			}
		}

		target::tacpoint_t* convert_points(const tacpoint_t* points, const unsigned short count, utils::memory::allocator& allocator)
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
				result[i].m_GraphIdx = static_cast<unsigned char>(points[i].m_GraphIdx);
				result[i].m_TypeAndZone = static_cast<unsigned char>(points[i].m_Type & 0x7);
				result[i].m_SearchNext = convert_point_index(points[i].m_SearchNext);
				result[i].m_SearchPrev = convert_point_index(points[i].m_SearchPrev);
			}

			return result;
		}

		target::TacVisGraphRow* convert_vis_graph(const TacVisGraphRow* rows, const unsigned int row_count, utils::memory::allocator& allocator)
		{
			if (!rows || !row_count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::TacVisGraphRow>(row_count);
			for (auto i = 0u; i < row_count; i++)
			{
				if (rows[i].m_Vis)
				{
					result[i].entries = allocator.allocate<target::TacVisGraphEntry>();
					result[i].entries[0].m_Start = rows[i].m_Start;
					result[i].entries[0].m_End = rows[i].m_End;
					result[i].entries[0].m_Vis = rows[i].m_Vis;
					result[i].entryCount = 1;
				}
			}

			return result;
		}

		void convert_graph(const TacticalGraph& source, target::TacticalGraph& result, utils::memory::allocator& allocator)
		{
			result.m_NumPoints = source.m_NumPoints;
			result.m_Points = convert_points(source.m_Points, source.m_NumPoints, allocator);

			const auto row_count = source.m_NumPoints > 1 ? static_cast<unsigned int>(source.m_NumPoints - 1) : 0u;
			result.unknownCount = row_count;
			result.m_VisGraph = convert_vis_graph(source.m_VisGraph, row_count, allocator);

			convert_search_node(source.m_SearchRoot, result.m_SearchRoot, allocator);
			result.entNum = entity_num_none;
			result.disabled = false;
		}
	}

	target::TacticalGraphData* convert(TacticalGraphData* asset, utils::memory::allocator& allocator)
	{
		const auto converted = allocator.allocate<target::TacticalGraphData>();
		converted->name = target::xhash_named(map_name(asset->name));
		converted->m_NumTacGraphs = asset->m_NumTacGraphs;
		if (asset->m_TacGraphs && asset->m_NumTacGraphs > 0)
		{
			converted->m_TacGraphs = allocator.allocate_array<target::TacticalGraph>(asset->m_NumTacGraphs);
			for (auto i = 0; i < asset->m_NumTacGraphs; i++)
			{
				convert_graph(asset->m_TacGraphs[i], converted->m_TacGraphs[i], allocator);
			}
		}

		return converted;
	}

	void dump(TacticalGraphData* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		target::tactical_graph::dump(converted);
		add_csv_row("tacgraph", map_name(asset->name));
	}
}
