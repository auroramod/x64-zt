#include <std_include.hpp>
#include "enemyselector.hpp"

namespace zonetool::iw8
{
	void enemy_selector::read(zone_reader& reader, EnemySelector* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.read_script_string(asset->scrName);
		reader.pop_stream();
	}

	void enemy_selector::write(zone_base*, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		buf->pop_stream();
	}

	void enemy_selector::dump(EnemySelector* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("enemyselector\\"s + asset->name + ".enemyselectorb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		dump_script_string(dump, asset->scrName);
		dump.close();
	}

	EnemySelector* enemy_selector::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("enemyselector\\"s + name + ".enemyselectorb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing enemyselector \"%s\"...", name.data());

		auto* asset = read.read_single<EnemySelector>();
		asset->name = read.read_string();
		this->script_strings_.parse(read, asset->scrName);
		read.close();
		return asset;
	}

	void enemy_selector::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<EnemySelector>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void enemy_selector::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			this->script_strings_.prepare(buf, this->asset_->scrName);
		}
	}

	std::string enemy_selector::name()
	{
		return this->name_;
	}

	std::int32_t enemy_selector::type()
	{
		return ASSET_TYPE_ENEMY_SELECTOR;
	}
}
