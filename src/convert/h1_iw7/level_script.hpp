#pragma once

#include <h1/h1.hpp>

#include <set>
#include <string>

namespace zonetool::convert::h1_iw7::level_script
{
	bool is_animated_model(const std::string& path);
	bool is_shared(const std::string& path);
	std::string get_text(const zonetool::h1::RawFile* asset);
	std::string read(const std::string& path);
	std::set<std::string> find_start_deletes(const std::string& source);
	std::string port_plant_dvars(const std::string& source);
}
