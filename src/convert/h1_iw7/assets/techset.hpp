#pragma once

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace techset
		{
			extern std::unordered_map <std::int32_t, std::int32_t> technique_index_map;

			void dump(zonetool::h1::ComputeShader* asset);
			void dump(zonetool::h1::MaterialVertexShader* asset);
			void dump(zonetool::h1::MaterialHullShader* asset);
			void dump(zonetool::h1::MaterialDomainShader* asset);
			void dump(zonetool::h1::MaterialPixelShader* asset);

			zonetool::iw7::MaterialTechniqueSet* convert(zonetool::h1::MaterialTechniqueSet* asset, utils::memory::allocator& allocator);
			void dump(zonetool::h1::MaterialTechniqueSet* asset);

			void dump_ocean_techsets();
			void dump_ocean_material_data(const std::string& techset_name, const std::string& mat_name,
				const std::vector<std::pair<std::uint32_t, std::array<float, 4>>>& constants);

			struct stock_techsets
			{
				std::set<std::string> zones;
				std::set<std::string> names;
			};

			void use_stock_techset(const std::string& name);
			stock_techsets dump_stock_techsets(const std::filesystem::path& iw7_folder);
		}
	}
}