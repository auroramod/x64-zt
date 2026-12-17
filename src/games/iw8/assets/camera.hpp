#pragma once
#include "../iw8.hpp"

namespace zonetool::iw8
{
	class camera_def : public asset_interface
	{
	private:
		std::string name_;
		CameraDef* asset_ = nullptr;

	public:
		CameraDef* parse(const std::string& name, zone_memory* mem);

		void init(const std::string& name, zone_memory* mem) override;

		void* pointer() override { return asset_; }
		bool referenced() override { return name_.starts_with(","); }
		std::string name() override;
		std::int32_t type() override;
		using struct_164 = CameraDef_164;
		static void read(zone_reader& reader, CameraDef* asset);
		static void read_164(zone_reader& reader, CameraDef_164* raw, CameraDef* asset);
		void write(zone_base* zone, zone_buffer* buffer) override;

		static void dump(CameraDef* asset);
	};
}
