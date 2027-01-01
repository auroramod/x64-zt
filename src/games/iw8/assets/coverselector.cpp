#include <std_include.hpp>
#include "coverselector.hpp"

namespace zonetool::iw8
{
	void cover_selector::read(zone_reader& reader, CoverSelector* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.read_script_string(asset->scrName);
		reader.pop_stream();
	}

	void cover_selector::write(zone_base*, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		buf->pop_stream();
	}

	void cover_selector::dump(CoverSelector* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("coverselector\\"s + asset->name + ".coverselectorb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		dump_script_string(dump, asset->scrName);
		dump.close();
	}

	CoverSelector* cover_selector::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("coverselector\\"s + name + ".coverselectorb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing coverselector \"%s\"...", name.data());

		auto* asset = read.read_single<CoverSelector>();
		asset->name = read.read_string();
		this->script_strings_.parse(read, asset->scrName);
		read.close();
		return asset;
	}

	void cover_selector::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<CoverSelector>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void cover_selector::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			this->script_strings_.prepare(buf, this->asset_->scrName);
		}
	}

	std::string cover_selector::name()
	{
		return this->name_;
	}

	std::int32_t cover_selector::type()
	{
		return ASSET_TYPE_COVER_SELECTOR;
	}
}
