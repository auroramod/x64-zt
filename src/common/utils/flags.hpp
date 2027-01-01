#pragma once

#include <string>
#include <optional>

namespace utils::flags
{
	bool has_flag(const std::string& flag);
	std::optional<std::string> get_flag(const std::string& flag);
	std::optional<std::string> get_flag(const std::string& flag, const std::string& shortname);
	std::string get_flag(const std::string& flag, const std::string& shortname,
		const std::string& default_);
	unsigned int get_thread_count();

	class scoped_flag
	{
	public:
		scoped_flag(std::string name, std::optional<std::string> value = std::nullopt);
		~scoped_flag();

		scoped_flag(const scoped_flag&) = delete;
		scoped_flag& operator=(const scoped_flag&) = delete;

	private:
		std::string key_;
		bool had_previous_{false};
		std::optional<std::string> previous_;
	};
}
