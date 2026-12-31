#include <std_include.hpp>
#include "../converter.hpp"

namespace zonetool::jup::converter::t10::tacticalgraph
{
	namespace
	{
		namespace target = zonetool::t10;

		constexpr unsigned short no_zone_node = 0xFFFF;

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
				result[i].m_Flags = 1;
				result[i].m_ZoneNodeIdx = no_zone_node;
				result[i].m_SearchNext = points[i].m_SearchNext;
				result[i].m_SearchPrev = points[i].m_SearchPrev;
			}

			return result;
		}

		void flatten_search_tree(const tacpoint_search_node_t& source, const std::size_t index,
			std::vector<target::tacpoint_search_node_t>& nodes)
		{
			auto& dest = nodes[index];
			std::memcpy(&dest.m_MidPoint, &source.m_MidPoint, sizeof(dest.m_MidPoint));
			std::memcpy(&dest.m_HalfSize, &source.m_HalfSize, sizeof(dest.m_HalfSize));
			dest.m_PointListRoot = source.m_PointListRoot;
			dest.m_FirstChildIndex = -1;

			if (!source.m_ChildNodes)
			{
				return;
			}

			const auto first_child = nodes.size();
			nodes[index].m_FirstChildIndex = static_cast<int>(first_child);
			nodes.resize(first_child + 4);

			for (auto i = 0; i < 4; i++)
			{
				if (source.m_ChildNodes[i])
				{
					flatten_search_tree(*source.m_ChildNodes[i], first_child + i, nodes);
				}
				else
				{
					auto& empty = nodes[first_child + i];
					const auto hx = source.m_HalfSize[0] * 0.5f;
					const auto hy = source.m_HalfSize[1] * 0.5f;
					empty.m_MidPoint[0] = source.m_MidPoint[0] + ((i & 1) ? hx : -hx);
					empty.m_MidPoint[1] = source.m_MidPoint[1] + ((i & 2) ? -hy : hy);
					empty.m_MidPoint[2] = source.m_MidPoint[2];
					empty.m_HalfSize[0] = hx;
					empty.m_HalfSize[1] = hy;
					empty.m_HalfSize[2] = source.m_HalfSize[2];
					empty.m_PointListRoot = -1;
					empty.m_FirstChildIndex = -1;
				}
			}
		}

		void convert_graph(const TacticalGraph& source, target::TacticalGraph& result, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::TacVisGraphRow) == sizeof(TacVisGraphRow));
			static_assert(sizeof(target::TacVisGraphRowChunk) == sizeof(TacVisGraphEntry));
			static_assert(sizeof(target::TacVisGraphSet) == sizeof(TacVisGraphSet));
			static_assert(sizeof(target::TacExposureChunkList) == sizeof(TacticalGraphUnknownC8));
			static_assert(sizeof(target::TacExposureChunk) == sizeof(TacticalGraphUnknownEntry));

			result.m_NumPoints = source.m_NumPoints;
			result.m_Points = convert_points(source.m_Points, source.m_NumPoints, allocator);

			if (source.m_VisGraph || source.visGraphSets)
			{
				result.m_VisGraph = allocator.allocate<target::TacVisGraph>();
				result.m_VisGraph->rowCount = source.unknownCount;
				result.m_VisGraph->rows = reinterpret_cast<target::TacVisGraphRow*>(source.m_VisGraph);
				result.m_VisGraph->setCount = source.visGraphSetCount;
				result.m_VisGraph->sets = reinterpret_cast<target::TacVisGraphSet*>(source.visGraphSets);
			}

			if (source.unknown30 || source.unknown40 || source.unknown48 || source.unknown50 || source.unknown60 || source.unknown68)
			{
				result.m_VisGraphCompressed = allocator.allocate<target::TacVisGraphCompressed>();
				result.m_VisGraphCompressed->rowCount = source.unknownCount;
				result.m_VisGraphCompressed->unknown8 = source.unknown30;
				result.m_VisGraphCompressed->unknown18Size = source.unknown40Size;
				result.m_VisGraphCompressed->unknown18 = source.unknown40;
				result.m_VisGraphCompressed->unknown20 = source.unknown48;
				result.m_VisGraphCompressed->unknown28 = source.unknown50;
				result.m_VisGraphCompressed->unknown38Count = source.unknown60Count;
				result.m_VisGraphCompressed->unknown38 = source.unknown60;
				result.m_VisGraphCompressed->unknown40 = source.unknown68;
			}

			std::vector<target::tacpoint_search_node_t> search_nodes(1);
			flatten_search_tree(source.m_SearchRoot, 0, search_nodes);
			result.m_NumSearchNodes = static_cast<unsigned int>(search_nodes.size());
			result.m_SearchNodes = allocator.allocate_array<target::tacpoint_search_node_t>(search_nodes.size());
			std::memcpy(result.m_SearchNodes, search_nodes.data(), search_nodes.size() * sizeof(target::tacpoint_search_node_t));

			result.name = source.name;
			result.unknown30 = source.unknownA4;
			result.entNum = source.entNum;
			result.disabled = source.disabled;
			std::memcpy(result.unknown39, source.unknownAD, sizeof(result.unknown39));
			result.unknown40Size = source.unknownB0Size;
			result.unknown40 = source.unknownB8;
			result.m_NumExposureLists = source.unknownC0Count;
			result.m_ExposureLists = reinterpret_cast<target::TacExposureChunkList*>(source.unknownC8);
		}

		target::TacticalGraphData* convert(const TacticalGraphData* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::TacticalGraphData>();
			result->name.value = asset->name.value;
			result->m_NumTacGraphs = asset->m_NumTacGraphs;
			if (asset->m_TacGraphs && asset->m_NumTacGraphs > 0)
			{
				result->m_TacGraphs = allocator.allocate_array<target::TacticalGraph>(asset->m_NumTacGraphs);
				for (auto i = 0; i < asset->m_NumTacGraphs; i++)
				{
					convert_graph(asset->m_TacGraphs[i], result->m_TacGraphs[i], allocator);
				}
			}

			result->unknown18 = asset->unknown28;
			result->unknown18Count = asset->unknown28Count;
			return result;
		}
	}

	void dump(TacticalGraphData* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		target::tactical_graph::dump(converted);
		add_server_asset(target::type_to_string(target::ASSET_TYPE_TACGRAPH), target::get_asset_name(target::ASSET_TYPE_TACGRAPH, converted));
	}
}
