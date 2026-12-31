#pragma once

namespace zonetool::iw6::converter::iw7::h1_stage
{
	void setup(const std::filesystem::path& target_game_path);
	void dump(std::int32_t type, void* header);
	void finish(const std::string& zone_name);
}
