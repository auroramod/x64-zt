#pragma once

#include "../zone/loader.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace zonetool::iw7
{
	namespace level_builder
	{
		struct stock_map
		{
			std::shared_ptr<database> assets;
			std::unique_ptr<loaded_zone> zone;

			template <typename T>
			const T* find(const XAssetType type) const
			{
				if (this->zone)
				{
					for (const auto& asset : this->zone->assets)
					{
						if (asset.type == type && !asset.referenced)
						{
							return static_cast<const T*>(asset.header);
						}
					}
				}

				return nullptr;
			}
		};

		stock_map load_stock_map(const std::filesystem::path& iw7_folder);
		std::string strip_script_comments(const std::string& text);

		void dump_net_const_strings(const std::vector<std::string>& anims = {});
		void dump_empty_glass_world(const char* name);
		void dump_empty_fx_world(const char* name);
		void dump_impact_table(const stock_map& stock_map, const std::string& map);
		void dump_script(const std::string& name, const std::string& source);
		void dump_vision(const std::string& name, const std::string& source_text, const std::string& art_script = {});

		GfxImage* generate_lightmap_second_unorm(const char* name, unsigned short width, unsigned short height,
			utils::memory::allocator& allocator);
		GfxImage* generate_ies_lookup(utils::memory::allocator& allocator);

		std::uint16_t bc6h_float_to_half(float value);
		void bc6h_encode_block(const std::uint16_t texels[16][3], std::uint8_t* out);
		unsigned int bc6h_surface_bytes(unsigned int width);
	}
}
