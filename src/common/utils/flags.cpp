#include "flags.hpp"
#include "string.hpp"
#include "win_include.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace utils::flags
{
	namespace
	{
		std::once_flag parse_once;
		std::shared_mutex flags_mutex;

		using flag_map_t = std::unordered_map<std::string, std::optional<std::string>>;

		flag_map_t& get_flags()
		{
			static flag_map_t map = {};
			return map;
		}

		void parse_flags(flag_map_t& flags)
		{
			int num_args;
			auto* const argv = CommandLineToArgvW(GetCommandLineW(), &num_args);

			flags.clear();

			if (argv)
			{
				std::optional<std::string> last_flag{};
				for (auto i = 0; i < num_args; ++i)
				{
					std::wstring wide_flag(argv[i]);
					if (!wide_flag.empty() && wide_flag[0] == L'-')
					{
						wide_flag.erase(wide_flag.begin());
						const auto flag = string::to_lower(string::convert(wide_flag));

						last_flag = flag;
						flags[flag] = {};
					}
					else if (last_flag.has_value())
					{
						const auto& flag = last_flag.value();

						flags[flag] = string::convert(wide_flag);
						last_flag = {};
					}
				}

				LocalFree(argv);
			}
		}

		void check_parse_flags()
		{
			std::call_once(parse_once, []
			{
				parse_flags(get_flags());
			});
		}
	}

	bool has_flag(const std::string& flag)
	{
		check_parse_flags();
		const auto key = string::to_lower(flag);
		std::shared_lock lock(flags_mutex);
		return get_flags().contains(key);
	}

	std::optional<std::string> get_flag(const std::string& flag)
	{
		check_parse_flags();
		const auto key = string::to_lower(flag);
		std::shared_lock lock(flags_mutex);
		const auto& flags = get_flags();
		if (const auto it = flags.find(key); it != flags.end())
		{
			return it->second;
		}

		return {};
	}

	scoped_flag::scoped_flag(std::string name, std::optional<std::string> value)
		: key_(string::to_lower(name))
	{
		check_parse_flags();
		std::unique_lock lock(flags_mutex);
		auto& flags = get_flags();
		if (const auto it = flags.find(this->key_); it != flags.end())
		{
			this->had_previous_ = true;
			this->previous_ = it->second;
		}

		flags[this->key_] = std::move(value);
	}

	scoped_flag::~scoped_flag()
	{
		std::unique_lock lock(flags_mutex);
		auto& flags = get_flags();
		if (this->had_previous_)
		{
			flags[this->key_] = std::move(this->previous_);
		}
		else
		{
			flags.erase(this->key_);
		}
	}

	std::optional<std::string> get_flag(const std::string& flag, const std::string& shortname)
	{
		auto value = get_flag(flag);
		if (!value.has_value())
		{
			value = get_flag(shortname);
		}
		return value;
	}

	std::string get_flag(const std::string& flag, const std::string& shortname,
		const std::string& default_)
	{
		const auto value = get_flag(flag, shortname);
		if (!value.has_value())
		{
			return default_;
		}
		return value.value();
	}

	unsigned int get_thread_count()
	{
		static const auto count = []
		{
			const auto value = get_flag("threads");
			const auto requested = value ? std::strtoul(value->data(), nullptr, 10) : 0ul;
			if (requested)
			{
				return static_cast<unsigned int>(requested);
			}

			const auto hw = std::thread::hardware_concurrency();
			return hw > 1u ? hw - 1u : 1u;
		}();
		return count;
	}
}
