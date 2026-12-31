#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>

namespace zonetool
{
	void progress_before_log() noexcept;

	class progress_bar
	{
	public:
		progress_bar(std::string label, std::size_t total, std::string unit = {});
		~progress_bar();

		progress_bar(const progress_bar&) = delete;
		progress_bar& operator=(const progress_bar&) = delete;

		void advance(std::size_t delta = 1);
		void set(std::size_t value);
		void set_detail(std::string_view detail);
		void finish();

	private:
		void maybe_render(bool force);

		std::string label_;
		std::string unit_;
		std::size_t total_;
		std::atomic<std::size_t> current_{0};
		std::atomic<std::int64_t> last_render_ms_{0};
		std::chrono::steady_clock::time_point start_;
		std::string detail_;
		bool finished_{false};
		bool active_{false};
	};
}
