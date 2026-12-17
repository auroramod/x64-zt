#include <std_include.hpp>
#include "cinematicmotion.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_shake(Walk walk, CinematicShakeDef& shake)
		{
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, shake.moveSpeedModifiers.nonLinearMap);
			walk.asset(ASSET_TYPE_RUMBLE_GRAPH, shake.viewSpeedModifiers.nonLinearMap);
		}

		template <typename Walk>
		void walk_cinematic_motion(Walk walk, CinematicMotionDef& asset)
		{
			walk_shake(walk, asset.camera_shake_rotation);
			walk_shake(walk, asset.camera_shake_translation);
		}
	}

	void cinematic_motion::read(zone_reader& reader, CinematicMotionDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_cinematic_motion(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void cinematic_motion::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_cinematic_motion(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void cinematic_motion::dump(CinematicMotionDef* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("cinematicmotion\\"s + asset->name + ".cinematicmotionb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_cinematic_motion(dump_walk{dump}, *asset);
		dump.close();
	}

	CinematicMotionDef* cinematic_motion::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("cinematicmotion\\"s + name + ".cinematicmotionb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing cinematicmotion \"%s\"...", name.data());

		auto* asset = read.read_single<CinematicMotionDef>();
		asset->name = read.read_string();
		walk_cinematic_motion(parse_walk{read}, *asset);
		read.close();
		return asset;
	}

	void cinematic_motion::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<CinematicMotionDef>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void cinematic_motion::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_cinematic_motion(depend_walk{zone}, *this->asset_);
	}

	std::string cinematic_motion::name()
	{
		return this->name_;
	}

	std::int32_t cinematic_motion::type()
	{
		return ASSET_TYPE_CINEMATIC_MOTION;
	}
}
