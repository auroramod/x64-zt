#include <std_include.hpp>

#include "../include.hpp"
#include "tacticalgraph.hpp"

namespace zonetool::iw9::converter::jup::tacticalgraph
{
	namespace
	{
		namespace target = zonetool::jup;

		constexpr auto point_exposure_bits = 194u;

		struct height_range
		{
			bool valid = false;
			float min = 0.0f;
			float max = 0.0f;

			void add(const float height)
			{
				if (!this->valid)
				{
					this->min = height;
					this->max = height;
					this->valid = true;
					return;
				}

				this->min = std::min(this->min, height);
				this->max = std::max(this->max, height);
			}

			void add(const height_range& other)
			{
				if (!other.valid)
				{
					return;
				}

				this->add(other.min);
				this->add(other.max);
			}
		};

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
				result[i].m_Type = static_cast<unsigned char>(points[i].m_TypeAndZone & 0x7u);
				result[i].m_ZoneIdx = static_cast<unsigned char>(points[i].m_TypeAndZone >> 3);
				result[i].m_SearchNext = points[i].m_SearchNext;
				result[i].m_SearchPrev = points[i].m_SearchPrev;
			}

			return result;
		}

		height_range convert_node(const TacticalGraph& graph, const tacpoint_search_node_t& source, target::tacpoint_search_node_t& result,
			utils::memory::allocator& allocator)
		{
			height_range range;
			auto index = source.m_PointListRoot;
			for (auto i = 0u; i < graph.m_NumPoints && index >= 0 && static_cast<unsigned int>(index) < graph.m_NumPoints; i++)
			{
				range.add(graph.m_Points[index].m_Pos[2]);
				index = graph.m_Points[index].m_SearchNext;
			}

			result.m_PointListRoot = source.m_PointListRoot;
			if (source.m_ChildNodes)
			{
				result.m_ChildNodes = allocator.allocate_array<target::tacpoint_search_node_t*>(4);
				for (auto i = 0; i < 4; i++)
				{
					if (source.m_ChildNodes[i])
					{
						result.m_ChildNodes[i] = allocator.allocate<target::tacpoint_search_node_t>();
						range.add(convert_node(graph, *source.m_ChildNodes[i], *result.m_ChildNodes[i], allocator));
					}
				}
			}

			result.m_MidPoint[0] = source.m_MidPoint[0];
			result.m_MidPoint[1] = source.m_MidPoint[1];
			result.m_MidPoint[2] = range.valid ? (range.max + range.min) * 0.5f : 0.0f;
			result.m_HalfSize[0] = source.m_HalfSize[0];
			result.m_HalfSize[1] = source.m_HalfSize[1];
			result.m_HalfSize[2] = range.valid ? (range.max - range.min) * 0.5f : 0.0f;
			return range;
		}

		void convert_graph(const TacticalGraph& source, target::TacticalGraph& result, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::tacpoint_t) == sizeof(tacpoint_t));
			static_assert(sizeof(target::TacVisGraphRow) == sizeof(TacVisGraphRow));
			static_assert(sizeof(target::TacVisGraphEntry) == sizeof(TacVisGraphEntry));
			static_assert(sizeof(target::TacVisGraphSet) == sizeof(TacVisGraphSet));
			static_assert(sizeof(target::TacticalGraphUnknown98) == sizeof(TacticalGraphUnknown90));
			static_assert(offsetof(target::TacticalGraph, m_SearchRoot) == offsetof(TacticalGraph, m_SearchRoot));

			std::memcpy(&result, &source, offsetof(TacticalGraph, m_SearchRoot));
			result.m_Points = convert_points(source.m_Points, source.m_NumPoints, allocator);
			convert_node(source, source.m_SearchRoot, result.m_SearchRoot, allocator);
			result.unknown98 = reinterpret_cast<target::TacticalGraphUnknown98*>(source.unknown90);
			result.name = source.name;
			result.unknownA4 = source.unknown9C;
			result.entNum = source.entNum;
			result.disabled = source.disabled;
			std::memcpy(result.unknownAD, source.unknownA5, sizeof(result.unknownAD));

			if (!source.unknown90 && source.m_NumPoints)
			{
				result.unknownB0Size = (source.m_NumPoints * point_exposure_bits + 7) >> 3;
				result.unknownB8 = allocator.allocate_array<char>(result.unknownB0Size);
			}
		}
	}

	void dump(TacticalGraphData* asset)
	{
		static_assert(sizeof(target::TacticalGraphData) == sizeof(TacticalGraphData));

		utils::memory::allocator allocator;
		target::TacticalGraphData converted;
		std::memcpy(&converted, asset, sizeof(converted));
		converted.m_TacGraphs = allocator.allocate_array<target::TacticalGraph>(asset->m_NumTacGraphs);
		for (auto i = 0; i < asset->m_NumTacGraphs; i++)
		{
			convert_graph(asset->m_TacGraphs[i], converted.m_TacGraphs[i], allocator);
		}

		target::tactical_graph::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_TACGRAPH), target::get_asset_name(target::ASSET_TYPE_TACGRAPH, &converted));
	}
}
