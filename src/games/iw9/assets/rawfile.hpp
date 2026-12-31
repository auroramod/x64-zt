#pragma once
#include "../iw9.hpp"

namespace zonetool::iw9
{
	class rawfile : public asset_interface
	{
	private:
		std::string name_;
		RawFile* asset_ = nullptr;

	public:
		RawFile* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;
		void prepare(zone_buffer* buf, zone_memory* mem) override;
		void load_depending(zone_base* zone) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		static void read(zone_reader& reader, RawFile* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(RawFile* asset);
	};

	template <typename Walk>
	void walk_bundle_object(Walk walk, ScriptBundleObject& object);

	template <typename Walk>
	void walk_bundle_value(Walk walk, ScriptBundleValue& value)
	{
		if (value.type == SCRIPT_BUNDLE_VALUE_OBJECT)
		{
			walk_bundle_object(walk, value.u.object);
		}
		else if (value.type == SCRIPT_BUNDLE_VALUE_ARRAY)
		{
			auto& array = value.u.array;
			if (const auto values = walk.array(array.values, array.valueCount, 7))
			{
				for (auto i = 0u; i < array.valueCount; i++)
				{
					walk_bundle_value(walk, values[i]);
				}
			}
		}
	}

	template <typename Walk>
	void walk_bundle_object(Walk walk, ScriptBundleObject& object)
	{
		if (const auto entries = walk.array(object.entries, object.entryCount, 7))
		{
			for (auto i = 0u; i < object.entryCount; i++)
			{
				walk_bundle_value(walk, entries[i].value);
			}
		}
	}

	template <typename Walk>
	void walk_script_bundle_data(Walk walk, ScriptBundleData& data)
	{
		walk.array(data.buffer, data.bufferSize, 0);
		walk_bundle_object(walk, data.root);
	}

	class script_bundle : public walked_asset<script_bundle, ScriptBundle, ASSET_TYPE_SCRIPT_BUNDLE>
	{
	public:
		static constexpr auto folder = "scriptbundle";
		static constexpr auto extension = ".scriptbundleb";

		template <typename Walk>
		static void walk(Walk walk, ScriptBundle& asset);
	};

	extern template class walked_asset<script_bundle, ScriptBundle, ASSET_TYPE_SCRIPT_BUNDLE>;

	class map_info : public walked_asset<map_info, MapInfo, ASSET_TYPE_MAPINFO>
	{
	public:
		static constexpr auto folder = "mapinfo";
		static constexpr auto extension = ".mapinfob";

		template <typename Walk>
		static void walk(Walk walk, MapInfo& asset);
	};

	extern template class walked_asset<map_info, MapInfo, ASSET_TYPE_MAPINFO>;

	class map_table : public walked_asset<map_table, MapTable, ASSET_TYPE_MAPTABLE>
	{
	public:
		static constexpr auto folder = "maptable";
		static constexpr auto extension = ".maptableb";

		template <typename Walk>
		static void walk(Walk walk, MapTable& asset);
	};

	extern template class walked_asset<map_table, MapTable, ASSET_TYPE_MAPTABLE>;
}
