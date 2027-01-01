#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class vehicle : public asset_interface
	{
	private:
		std::string name_;
		VehicleDef* asset_ = nullptr;
		script_string_map script_strings_;

	public:
		VehicleDef* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;
		void prepare(zone_buffer* buf, zone_memory* mem) override;
		void load_depending(zone_base* zone) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		using struct_164 = VehicleDef_164;
		static void read(zone_reader& reader, VehicleDef* asset);
		static void read_164(zone_reader& reader, VehicleDef_164* raw, VehicleDef* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(VehicleDef* asset);
	};
}
