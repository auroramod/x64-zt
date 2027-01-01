#pragma once

#include <compare>
#include <cstdint>
#include <optional>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace material
		{
			struct layered_vld_info
			{
				std::uint8_t layer_count;
				std::uint8_t normal_count;
			};

			enum class effect_geometry : std::uint8_t
			{
				quad,
				mesh,
				trail,
				cloud,
			};

			struct effect_use
			{
				effect_geometry geometry;
				bool lit;
				auto operator<=>(const effect_use&) const = default;
			};

			struct native_materials
			{
				bool (*dump)(const char* name);
				bool (*keeps_vertex_layers)(const char* name);
				bool (*reads_vertex_light)(const char* name);
				bool (*dump_effect)(const char* name, const effect_use& use, const char* output_name);
			};

			void set_native_materials(const native_materials& callbacks);
			bool keeps_vertex_layers(const zonetool::h1::Material* asset);
			bool reads_vertex_light(const zonetool::h1::Material* asset);
			bool dump_native_effect(const zonetool::h1::Material* asset, const effect_use& use, const std::string& output_name);
			std::optional<layered_vld_info> get_layered_world_vld_info(const zonetool::h1::Material* asset);
			void dump(zonetool::h1::Material* asset);
			void dump(zonetool::h1::Material* asset, bool force_unlit_effect, const char* name_override = nullptr);
		}
	}
}
