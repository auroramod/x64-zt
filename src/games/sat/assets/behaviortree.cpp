#include <std_include.hpp>
#include "behaviortree.hpp"
#include "rawfile.hpp"

namespace zonetool::sat
{
	namespace
	{
		template <typename Walk, typename T>
		void walk_array(Walk& walk, BotBtArray<T>& array, const std::uint32_t alignment)
		{
			walk.array(array.entries, array.count, alignment);
		}

		template <typename Walk>
		void walk_bundles(Walk& walk, BotBtArray<BotBtBundle>& array)
		{
			if (const auto entries = walk.array(array.entries, array.count, 7))
			{
				for (auto i = 0ull; i < array.count; i++)
				{
					walk_bundle_data(walk, entries[i].data);
				}
			}
		}

		template <typename Walk>
		void walk_groups(Walk& walk, BotBtArray<BotBtGroup>& array)
		{
			if (const auto groups = walk.array(array.entries, array.count, 7))
			{
				for (auto i = 0ull; i < array.count; i++)
				{
					auto& group = groups[i];
					if (const auto entries = walk.array(group.entries.entries, group.entries.count, 7))
					{
						for (auto j = 0ull; j < group.entries.count; j++)
						{
							walk_bundle_data(walk, entries[j].data);
						}
					}

					walk_bundle_data(walk, group.data);
				}
			}
		}

		template <typename Walk>
		void walk_curve(Walk& walk, BotBtCurve& curve)
		{
			if (const auto entries = walk.array(curve.entries, curve.count, 7))
			{
				for (auto i = 0u; i < curve.count; i++)
				{
					walk.array(entries[i].unknown0, entries[i].unknown0Count, 3);
					walk.array(entries[i].unknown10, entries[i].unknown10Size, 0);
				}
			}
		}

		template <typename Walk>
		void walk_params(Walk& walk, BehaviorTreeParam*& field, const unsigned int count)
		{
			if (const auto params = walk.array(field, count, 3))
			{
				for (auto i = 0u; i < count; i++)
				{
					if (params[i].type == 2)
					{
						walk.script_string(params[i].value);
					}
				}
			}
		}

		template <typename Walk>
		void walk_values(Walk& walk, BehaviorSequencerValue*& field, const unsigned int count)
		{
			if (const auto values = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					if (values[i].type == 1)
					{
						walk.script_string(values[i].value);
					}
				}
			}
		}

		template <typename Walk>
		void walk_value_list(Walk& walk, BehaviorSequencerValueList& list)
		{
			walk.script_string(list.name);
			walk_values(walk, list.values, list.valueCount);
		}

		template <typename Walk>
		void walk_param(Walk& walk, BehaviorSequencerParam& param)
		{
			walk.script_string(param.name);
			walk_values(walk, param.values, param.valueCount);
		}

		template <typename Walk>
		void walk_param_list(Walk& walk, BehaviorSequencerParamList& list)
		{
			for (auto& param : list.params)
			{
				walk_param(walk, param);
			}
		}

		template <typename Walk>
		void walk_step(Walk& walk, BehaviorSequencerStep& step)
		{
			walk.array(step.unknown0, step.numUnknown0, 3);
			walk.array(step.unknown8, step.numUnknown8, 3);

			if (step.dataType == 1)
			{
				for (auto& list : step.data.params.lists)
				{
					walk_value_list(walk, list);
				}
			}
			else if (step.dataType == 2)
			{
				for (auto& branch : step.data.branches)
				{
					walk_values(walk, branch.values, branch.valueCount);
				}
			}
			else if (step.dataType == 3)
			{
				walk_param_list(walk, step.data.paramList);
			}

			walk.script_string(step.unknown4C0);
			walk.script_string(step.unknown4C4);
			walk.script_string(step.unknown528);
			walk.script_string(step.unknown52C);

			for (auto& list : step.unknown1A0)
			{
				walk_param_list(walk, list);
			}
		}
	}

	template <typename Walk>
	void behavior_tree::walk(Walk walk, BehaviorTree& asset)
	{
		if (const auto nodes = walk.array(asset.nodes, asset.nodeCount, 7))
		{
			for (auto i = 0u; i < asset.nodeCount; i++)
			{
				walk.string(nodes[i].name);
				if (nodes[i].type == 7)
				{
					walk_params(walk, nodes[i].params.params, nodes[i].params.paramCount);
				}
			}
		}

		walk.array(asset.funcIDs, asset.funcCount, 3);
		walk_bytes(walk, asset.unknown18, 0x10 * asset.funcCount, 7);

		if (const auto decorators = walk.array(asset.decorators, asset.decoratorCount, 7))
		{
			for (auto i = 0u; i < asset.decoratorCount; i++)
			{
				auto& decorator = decorators[i];
				if (decorator.type <= 2)
				{
					walk_params(walk, decorator.u.params.params, decorator.u.params.paramCount);
				}
				else if (decorator.type == 8)
				{
					walk_params(walk, decorator.u.compare.params, decorator.u.compare.paramCount);
				}
			}
		}
	}

	template <typename Walk>
	void behavior_sequencer::walk(Walk walk, BehaviorSequencer& asset)
	{
		walk.script_string(asset.unknown8);

		if (const auto entries = walk.array(asset.unknown10, asset.numUnknown10, 7))
		{
			for (auto i = 0u; i < asset.numUnknown10; i++)
			{
				if (entries[i].type == 1)
				{
					walk.script_string(entries[i].unknown10);
				}
			}
		}

		walk.array(asset.unknown18, asset.numUnknown18, 7);

		if (const auto steps = walk.array(asset.steps, asset.stepCount, 7))
		{
			for (auto i = 0u; i < asset.stepCount; i++)
			{
				walk_step(walk, steps[i]);
			}
		}

		walk.array(asset.unknown28, asset.numUnknown28, 3);

		if (const auto entries = walk.array(asset.unknown30, asset.numUnknown30, 7))
		{
			for (auto i = 0u; i < asset.numUnknown30; i++)
			{
				if (entries[i].type == 2 && entries[i].valueType == 1)
				{
					walk.script_string(entries[i].value);
				}
			}
		}

		if (const auto entries = walk.array(asset.unknown38, asset.numUnknown38, 7))
		{
			for (auto i = 0u; i < asset.numUnknown38; i++)
			{
				auto& data = entries[i].data;
				switch (entries[i].type)
				{
				case 0:
				case 1:
					walk_param(walk, data.param);
					break;
				case 2:
				case 4:
					walk.script_string(data.string);
					break;
				case 9:
					walk_value_list(walk, data.list);
					break;
				case 10:
					walk_values(walk, data.list.values, data.list.valueCount);
					break;
				}
			}
		}

		if (const auto entries = walk.array(asset.unknown40, asset.numUnknown40, 3))
		{
			for (auto i = 0u; i < asset.numUnknown40; i++)
			{
				walk.script_string(entries[i].unknown0);
			}
		}

		walk.script_string(asset.unknown68);
		walk.script_string(asset.unknown6C);
		walk.script_string(asset.unknown70);
	}

	template <typename Walk>
	void ai_event_list::walk(Walk walk, AIEventList& asset)
	{
		walk.array(asset.events, asset.eventCount, 7);
	}

	template class walked_asset<ai_event_list, AIEventList, ASSET_TYPE_AI_EVENTLIST>;
	template class walked_asset<behavior_sequencer, BehaviorSequencer, ASSET_TYPE_BEHAVIORSEQUENCER>;
	template class walked_asset<behavior_tree, BehaviorTree, ASSET_TYPE_BEHAVIOR_TREE>;

	template <typename Walk>
	void bot_bt_constants::walk(Walk walk, BotBtConstants& asset)
	{
		walk_bundles(walk, asset.unknown28);
		walk_groups(walk, asset.unknown38);
		walk_bundles(walk, asset.unknown48);
		walk_bundles(walk, asset.unknown58);
		walk_bundles(walk, asset.unknown70);
		walk_bundles(walk, asset.unknown80);
		walk_array(walk, asset.unknownA0, 3);
		walk_bundles(walk, asset.unknownB0);
		walk_bundles(walk, asset.unknownC0);
		walk_array(walk, asset.unknownE0, 7);
		walk_bundles(walk, asset.unknown100);
		walk_bundles(walk, asset.unknown120);
		walk_array(walk, asset.unknown158.unknown0, 7);
		walk_array(walk, asset.unknown158.unknown10, 7);
		walk_bundles(walk, asset.unknown180);
		walk_bundles(walk, asset.unknown190);
		walk_groups(walk, asset.unknown1A0);
		walk_bundles(walk, asset.unknown1B0);
		walk_bundles(walk, asset.unknown1C0);
		walk_bundles(walk, asset.unknown1D8);
		walk_array(walk, asset.unknown1F8, 7);
		walk_bundles(walk, asset.unknown210);
		walk_bundles(walk, asset.unknown228);
		walk_bundles(walk, asset.unknown240);
		walk_bundles(walk, asset.unknown250);
		walk_bundles(walk, asset.unknown260);
		walk_array(walk, asset.unknown278, 7);
		walk_bundles(walk, asset.unknown288);
		walk_bundles(walk, asset.unknown298);
		walk_bundles(walk, asset.unknown2A8);
		walk_bundles(walk, asset.unknown2B8);
		walk_bundles(walk, asset.unknown2C8);
		walk_bundles(walk, asset.unknown2D8);
		walk_bundles(walk, asset.unknown2E8);
		walk_bundles(walk, asset.unknown2F8);
		walk_bundles(walk, asset.unknown308);
		walk_bundles(walk, asset.unknown318);
		walk_bundles(walk, asset.unknown328);
		walk_bundles(walk, asset.unknown338);
		walk_array(walk, asset.unknown348, 3);
		walk_array(walk, asset.unknown368, 7);
		walk_bundles(walk, asset.unknown390);
		walk_bundles(walk, asset.unknown3A0);
		walk_bundles(walk, asset.unknown3B0);
		walk_bundles(walk, asset.unknown3C0);
		walk_bundles(walk, asset.unknown3D0);
		walk_bundles(walk, asset.unknown3E8);
		walk_array(walk, asset.unknown450, 3);
		walk_array(walk, asset.unknown460, 3);
		walk_bundles(walk, asset.unknown480);
		walk_bundles(walk, asset.unknown490);
		walk_bundles(walk, asset.unknown4A0);
		walk_bundles(walk, asset.unknown580);
		walk_bundles(walk, asset.unknown598);
		walk_array(walk, asset.unknown5E0, 3);
		walk_array(walk, asset.unknown5F8, 3);
		walk_curve(walk, asset.unknown638);
		walk_curve(walk, asset.unknown650);
		walk_curve(walk, asset.unknown660);
		walk_curve(walk, asset.unknown670);
		walk_curve(walk, asset.unknown6B8);
		walk_curve(walk, asset.unknown6F0);
		walk_curve(walk, asset.unknown700);
		walk_array(walk, asset.unknown788, 3);
		walk_bundle_data(walk, asset.data);
	}

	template class walked_asset<bot_bt_constants, BotBtConstants, ASSET_TYPE_BOTBTCONSTANTS>;
}
