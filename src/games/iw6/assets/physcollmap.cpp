#include <std_include.hpp>
#include "physcollmap.hpp"

namespace zonetool::iw6
{
	PhysCollmap* phys_collmap::parse(const std::string& name, zone_memory* mem)
	{
		const auto path = "physcollmap\\"s + name + ".pc";

		assetmanager::reader read(mem);
		if (!read.open(path))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing physcollmap \"%s\"...", name.data());

		auto* asset = read.read_single<PhysCollmap>();
		asset->name = read.read_string();
		asset->geoms = read.read_array<PhysGeomInfo>();

		for (auto i = 0u; i < asset->count; i++)
		{
			auto* brush = asset->geoms[i].brushWrapper = read.read_single<BrushWrapper>();
			if (!brush)
			{
				continue;
			}

			brush->brush.sides = read.read_array<cbrushside_t>();
			for (auto side = 0; brush->brush.sides && side < brush->brush.numsides; side++)
			{
				brush->brush.sides[side].plane = read.read_single<cplane_s>();
			}
			brush->brush.baseAdjacentSide = read.read_array<cbrushedge_t>();
			brush->planes = read.read_array<cplane_s>();
		}

		read.close();

		return asset;
	}

	void phys_collmap::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<typename std::remove_reference<decltype(*this->asset_)>::type>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
		if (!this->asset_)
		{
			this->asset_ = db_find_x_asset_header_safe(XAssetType(this->type()), this->name().data()).physCollmap;
		}
	}

	void phys_collmap::prepare(zone_buffer* buf, zone_memory* mem)
	{
	}

	void phys_collmap::load_depending(zone_base* zone)
	{
	}

	std::string phys_collmap::name()
	{
		return this->name_;
	}

	std::int32_t phys_collmap::type()
	{
		return ASSET_TYPE_PHYSCOLLMAP;
	}

	namespace
	{
		void read_brush_wrapper(zone_reader& reader, BrushWrapper* brush)
		{
			if (const auto sides = reader.read_array(brush->brush.sides, 3, brush->brush.numsides))
			{
				for (auto i = 0; i < brush->brush.numsides; i++)
				{
					reader.read_single(sides[i].plane, 3);
				}
			}

			reader.read_array(brush->brush.baseAdjacentSide, 0, brush->totalEdgeCount);
			reader.read_array(brush->planes, 3, brush->brush.numsides);
		}
	}

	void phys_collmap::read(zone_reader& reader, PhysCollmap* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);

		if (const auto geoms = reader.read_array(asset->geoms, 3, asset->count))
		{
			for (auto i = 0u; i < asset->count; i++)
			{
				if (reader.read_single(geoms[i].brushWrapper, 3))
				{
					read_brush_wrapper(reader, geoms[i].brushWrapper);
				}
			}
		}

		reader.pop_stream();
	}

	void write_cbrush_wrapper(zone_base* zone, zone_buffer* buf, BrushWrapper* brush, cbrush_t* data)
	{
		auto* dest = data;

		if (data->sides)
		{
			auto* destsides = buf->write(data->sides, data->numsides);

			for (auto i = 0; i < data->numsides; i++)
			{
				buf->align(3);
				buf->write(data->sides[i].plane);
				buf->clear_pointer(&destsides[i].plane);
			}

			buf->clear_pointer(&dest->sides);
		}
		if (data->baseAdjacentSide)
		{
			buf->align(0);
			buf->write(data->baseAdjacentSide, brush->totalEdgeCount);
			buf->clear_pointer(&dest->baseAdjacentSide);
		}
	}

	void write_brush_wrapper(zone_base* zone, zone_buffer* buf, BrushWrapper* data)
	{
		auto* dest = data;
		dest = buf->write(data);

		write_cbrush_wrapper(zone, buf, dest, &dest->brush);

		if (data->planes)
		{
			buf->align(3);
			buf->write(data->planes, data->brush.numsides);
			buf->clear_pointer(&dest->planes);
		}
	}

	void write_phys_geom_info(zone_base* zone, zone_buffer* buf, PhysGeomInfo* data)
	{
		auto* dest = data;

		if (data->brushWrapper)
		{
			buf->align(3);
			write_brush_wrapper(zone, buf, dest->brushWrapper);
			buf->clear_pointer(&dest->brushWrapper);
		}
	}

	void phys_collmap::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);

		dest->name = buf->write_str(this->name());

		if (data->geoms)
		{
			buf->align(3);
			auto* geoms = buf->write(data->geoms, data->count);

			for (auto i = 0u; i < data->count; i++)
			{
				write_phys_geom_info(zone, buf, &geoms[i]);
			}
			buf->clear_pointer(&dest->geoms);
		}

		buf->pop_stream();
	}

	void phys_collmap::dump(PhysCollmap* asset)
	{
		const auto path = "physcollmap\\"s + asset->name + ".pc";

		assetmanager::dumper write;
		if (!write.open(path))
		{
			return;
		}

		write.dump_single(asset);
		write.dump_string(asset->name);
		write.dump_array(asset->geoms, asset->count);

		for (auto i = 0u; i < asset->count; i++)
		{
			const auto brush = asset->geoms[i].brushWrapper;
			write.dump_single(brush);
			if (!brush)
			{
				continue;
			}

			write.dump_array(brush->brush.sides, brush->brush.numsides);
			for (auto side = 0; brush->brush.sides && side < brush->brush.numsides; side++)
			{
				write.dump_single(brush->brush.sides[side].plane);
			}
			write.dump_array(brush->brush.baseAdjacentSide, brush->totalEdgeCount);
			write.dump_array(brush->planes, brush->brush.numsides);
		}

		write.close();
	}
}