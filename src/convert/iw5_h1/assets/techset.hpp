#pragma once

namespace zonetool::iw5::converter::h1
{
	namespace techset
	{
		struct stock_techset
		{
			std::string zone;
			std::vector<std::uint16_t> techniques;
		};

		struct stock_material
		{
			std::string zone;
			std::string name;
			std::vector<std::uint16_t> blends;
			std::vector<std::uint16_t> techniques;
		};

		struct stock_catalog
		{
			std::unordered_map<std::string, stock_techset> techsets;
			std::unordered_map<std::string, std::string> shaders;
			std::unordered_map<std::string, std::vector<stock_material>> materials;
		};

		struct used_material
		{
			std::string techset;
			std::vector<std::uint16_t> blends;
		};

		struct material_state
		{
			std::string techset;
			std::string material;
			std::string stock_material;
		};

		void set_h1_folder(const std::filesystem::path& folder);
		void use(const std::string& techset, const std::string& material, const std::vector<std::uint16_t>& source_blends);
		void dump_used();
	}
}
