#pragma once

#include <formats/havok_tagfile.hpp>

namespace zonetool::jup::converter::t10::havok
{
	const ::havok::tagfile::file& source_compendium();
	std::string convert_tagfile(std::string_view data, std::string_view owner);

	class shape_list
	{
	public:
		shape_list(std::string_view data, std::string_view owner);

		std::string replace_shape(std::string_view asset_data, std::size_t shape_index) const;

	private:
		std::size_t block_end(std::size_t offset) const;

		std::string owner_;
		::havok::tagfile::file file_;
		std::set<std::size_t> objects_;
		std::vector<std::uint32_t> types_;
	};
}
