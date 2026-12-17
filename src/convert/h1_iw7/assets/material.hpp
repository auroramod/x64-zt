#pragma once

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

			std::optional<layered_vld_info> get_layered_world_vld_info(const zonetool::h1::Material* asset);
			void dump(zonetool::h1::Material* asset);
			void dump(zonetool::h1::Material* asset, bool force_unlit_effect, const char* name_override = nullptr);
		}
	}
}
