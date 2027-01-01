#include <std_include.hpp>
#include "behaviortree.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_nodes(Walk walk, BehaviorTree& asset)
		{
			if (const auto nodes = walk.array(asset.nodes, asset.nodeCount, 7))
			{
				for (auto i = 0u; i < asset.nodeCount; i++)
				{
					walk.string(nodes[i].name);
				}
			}
		}

		template <typename Walk>
		void walk_behavior_tree(Walk walk, BehaviorTree& asset)
		{
			walk_nodes(walk, asset);
			walk.array(asset.funcIDs, asset.numFuncIDs, 3);
			walk.array(asset.decorators, asset.decoratorCount, 1);
		}
	}

	void behavior_tree::read(zone_reader& reader, BehaviorTree* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		if (is_loading_164())
		{
			walk_nodes(read_walk{reader}, *asset);
			reader.push_stream(XFILE_BLOCK_RUNTIME);
			reader.read_array(asset->funcIDs, 3, asset->numFuncIDs);
			reader.pop_stream();
			reader.read_array(asset->decorators, 1, asset->decoratorCount);
		}
		else
		{
			walk_behavior_tree(read_walk{reader}, *asset);
		}
		reader.pop_stream();
	}

	void behavior_tree::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_behavior_tree(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void behavior_tree::dump(BehaviorTree* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("behaviortree\\"s + asset->name + ".behaviortreeb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_behavior_tree(dump_walk{dump}, *asset);
		dump.close();
	}

	BehaviorTree* behavior_tree::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("behaviortree\\"s + name + ".behaviortreeb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing behaviortree \"%s\"...", name.data());

		auto* asset = read.read_single<BehaviorTree>();
		asset->name = read.read_string();
		walk_behavior_tree(parse_walk{read}, *asset);
		read.close();
		return asset;
	}

	void behavior_tree::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<BehaviorTree>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	std::string behavior_tree::name()
	{
		return this->name_;
	}

	std::int32_t behavior_tree::type()
	{
		return ASSET_TYPE_BEHAVIOR_TREE;
	}
}
