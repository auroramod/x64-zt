#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class animset : public asset_interface
	{
	private:
		std::string name_;
		Animset* asset_ = nullptr;
		script_string_map script_strings_;

	public:
		Animset* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;
		void prepare(zone_buffer* buf, zone_memory* mem) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		static void read(zone_reader& reader, Animset* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(Animset* asset);
	};

	class ai_asm : public asset_interface
	{
	private:
		std::string name_;
		ASM* asset_ = nullptr;
		script_string_map script_strings_;

	public:
		ASM* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;
		void prepare(zone_buffer* buf, zone_memory* mem) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		static void read(zone_reader& reader, ASM* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(ASM* asset);
	};
}
