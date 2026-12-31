#pragma once

namespace zonetool::iw6::converter::h1::techset
{
	struct light_setup_t
	{
		int l0;
		int s0;
		int l1;
		int s1;

		bool operator==(const light_setup_t&) const = default;
	};

	bool is_db_tech(std::uint32_t tech_type);
	bool is_sun_tech(std::uint32_t tech_type);
	std::optional<light_setup_t> get_light_setup(std::uint32_t tech_type);
}
