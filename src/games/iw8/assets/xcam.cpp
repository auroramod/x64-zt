#include <std_include.hpp>
#include "xcam.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_notifies(Walk walk, XAnimNotifyInfo*& field, const unsigned char count)
		{
			if (const auto notifies = walk.array(field, count, 3))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.script_string(notifies[i].name);
				}
			}
		}

		template <typename Walk>
		void walk_xcam(Walk walk, XCam& asset)
		{
			walk.string(asset.parent_scene);
			if (const auto target = walk.array(asset.targetModelBoneRoots, 1, 7))
			{
				walk.string(target->name);
				walk.array(target->animationFrames, target->frames, 3);
			}

			if (const auto cameras = walk.array(asset.cameras, asset.cameraCount, 7))
			{
				for (auto i = 0; i < asset.cameraCount; i++)
				{
					walk.string(cameras[i].name);
					walk.array(cameras[i].animationFrames, cameras[i].frames, 3);
				}
			}

			walk.array(asset.cameraSwitchParams, asset.frames, 3);
			if (const auto names = walk.array(asset.frameNames, asset.frameNameCount, 7))
			{
				for (auto i = 0; i < asset.frameNameCount; i++)
				{
					walk.string(names[i].frameName);
				}
			}

			walk_notifies(walk, asset.notify, asset.notifyCount);
			walk_notifies(walk, asset.startupNotify, asset.startupNotifyCount);
			walk_notifies(walk, asset.shutdownNotify, asset.shutdownNotifyCount);
		}

		template <typename Walk>
		void walk_execution(Walk walk, ExecutionDef& asset)
		{
			walk.script_string(asset.propWeaponAttachTag);
			walk.asset(ASSET_TYPE_XCAM, asset.xcamVictimStand);
			walk.asset(ASSET_TYPE_XCAM, asset.xcamVictimProne);
			walk.asset(ASSET_TYPE_XCAM, asset.xcamVictimLastStand);
		}
	}

	void xcam::read(zone_reader& reader, XCam* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_xcam(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void xcam::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_xcam(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void xcam::dump(XCam* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("xcam\\"s + asset->name + ".xcamb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_xcam(dump_walk{dump}, *asset);
		dump.close();
	}

	XCam* xcam::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("xcam\\"s + name + ".xcamb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing xcam \"%s\"...", name.data());

		auto* asset = read.read_single<XCam>();
		asset->name = read.read_string();
		walk_xcam(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void xcam::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<XCam>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void xcam::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			walk_xcam(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string xcam::name()
	{
		return this->name_;
	}

	std::int32_t xcam::type()
	{
		return ASSET_TYPE_XCAM;
	}

	void execution_def::read(zone_reader& reader, ExecutionDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_execution(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void execution_def::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_execution(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void execution_def::dump(ExecutionDef* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("execution\\"s + asset->name + ".executionb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_execution(dump_walk{dump}, *asset);
		dump.close();
	}

	ExecutionDef* execution_def::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("execution\\"s + name + ".executionb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing execution \"%s\"...", name.data());

		auto* asset = read.read_single<ExecutionDef>();
		asset->name = read.read_string();
		walk_execution(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void execution_def::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<ExecutionDef>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void execution_def::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			walk_execution(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	void execution_def::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_execution(depend_walk{zone}, *this->asset_);
	}

	std::string execution_def::name()
	{
		return this->name_;
	}

	std::int32_t execution_def::type()
	{
		return ASSET_TYPE_EXECUTION;
	}
}
