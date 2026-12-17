#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class localize : public asset_interface
	{
	private:
		std::string name_;
		LocalizeEntry* asset_ = nullptr;

	public:
		static bool parse_localizedstrings_json(zone_base* zone, const std::string& file_name);
		static bool parse_localizedstrings_file(zone_base* zone, const std::string& file_name);
		static LocalizeEntry* parse(const std::string& name, zone_memory* mem);

		void init(void* asset, zone_memory* mem) override;
		void init(const std::string& name, zone_memory* mem) override;

		void prepare(zone_buffer* buf, zone_memory* mem) override;
		void load_depending(zone_base* zone) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;

		static void read(zone_reader& reader, LocalizeEntry* asset);
		void write(zone_base* zone, zone_buffer* buf) override;
		static void dump(LocalizeEntry* asset);
	};
}
