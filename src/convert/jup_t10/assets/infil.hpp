#pragma once

namespace zonetool::jup::converter::t10::infil
{
	struct infil_zones
	{
		std::string intro;
		std::string ending;
	};

	void dump(const std::string& map_name);
	void reset();
	const std::optional<infil_zones>& zones();
	void convert_transient_info(const TransientInfo& source, zonetool::t10::TransientInfo& result, utils::memory::allocator& allocator);
}
