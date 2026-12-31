#include <std_include.hpp>
#include "progress.hpp"
#include "log.hpp"

#include <cmath>

namespace zonetool
{
	namespace
	{
		std::mutex g_progress_mutex;
		std::atomic<bool> g_tty_visible{false};
		std::size_t g_last_line_len = 0;

		bool detect_tty()
		{
			const auto handle = GetStdHandle(STD_OUTPUT_HANDLE);
			if (!handle || handle == INVALID_HANDLE_VALUE)
			{
				return false;
			}

			if (GetFileType(handle) != FILE_TYPE_CHAR)
			{
				return false;
			}

			DWORD mode = 0;
			return GetConsoleMode(handle, &mode) != 0;
		}

		bool is_tty()
		{
			static const bool tty = detect_tty();
			return tty;
		}

		std::string format_duration(const double seconds)
		{
			if (seconds < 0.0 || !std::isfinite(seconds))
			{
				return "?";
			}

			if (seconds < 60.0)
			{
				return std::format("{:.1f}s", seconds);
			}

			const auto total = static_cast<std::uint64_t>(seconds + 0.5);
			const auto mins = total / 60;
			const auto secs = total % 60;
			if (mins < 60)
			{
				return std::format("{}m{:02}s", mins, secs);
			}

			return std::format("{}h{:02}m{:02}s", mins / 60, mins % 60, secs);
		}

		void clear_tty_line_locked()
		{
			if (!g_tty_visible.load(std::memory_order_relaxed))
			{
				return;
			}

			if (g_last_line_len > 0)
			{
				std::string spaces(g_last_line_len, ' ');
				std::fwrite("\r", 1, 1, stdout);
				std::fwrite(spaces.data(), 1, spaces.size(), stdout);
				std::fwrite("\r", 1, 1, stdout);
				std::fflush(stdout);
			}

			g_tty_visible.store(false, std::memory_order_relaxed);
			g_last_line_len = 0;
		}
	}

	void progress_before_log() noexcept
	{
		if (!g_tty_visible.load(std::memory_order_relaxed))
		{
			return;
		}

		std::lock_guard lock(g_progress_mutex);
		clear_tty_line_locked();
	}

	progress_bar::progress_bar(std::string label, const std::size_t total, std::string unit)
		: label_(std::move(label))
		, unit_(std::move(unit))
		, total_(total)
		, start_(std::chrono::steady_clock::now())
		, active_(total > 0 && !is_quiet())
	{
		if (this->active_ && is_tty())
		{
			this->maybe_render(true);
		}
	}

	progress_bar::~progress_bar()
	{
		this->finish();
	}

	void progress_bar::advance(const std::size_t delta)
	{
		if (!this->active_ || delta == 0)
		{
			return;
		}

		const auto value = this->current_.fetch_add(delta, std::memory_order_relaxed) + delta;
		if (value >= this->total_)
		{
			this->maybe_render(false);
			return;
		}

		const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now() - this->start_).count();
		const auto interval = is_tty() ? 150 : 3000;
		auto prev = this->last_render_ms_.load(std::memory_order_relaxed);
		if (now_ms - prev >= interval && this->last_render_ms_.compare_exchange_strong(prev, now_ms, std::memory_order_relaxed))
		{
			this->maybe_render(false);
		}
	}

	void progress_bar::set(const std::size_t value)
	{
		if (!this->active_)
		{
			return;
		}

		this->current_.store(value, std::memory_order_relaxed);
		const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now() - this->start_).count();
		const auto interval = is_tty() ? 150 : 3000;
		auto prev = this->last_render_ms_.load(std::memory_order_relaxed);
		if (now_ms - prev >= interval && this->last_render_ms_.compare_exchange_strong(prev, now_ms, std::memory_order_relaxed))
		{
			this->maybe_render(false);
		}
	}

	void progress_bar::set_detail(const std::string_view detail)
	{
		if (!this->active_ || !is_tty())
		{
			return;
		}

		std::lock_guard lock(g_progress_mutex);
		this->detail_.assign(detail);
	}

	void progress_bar::finish()
	{
		if (this->finished_)
		{
			return;
		}
		this->finished_ = true;

		if (!this->active_)
		{
			return;
		}

		const auto done = std::min(this->current_.load(std::memory_order_relaxed), this->total_);
		const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - this->start_).count();

		std::lock_guard lock(g_progress_mutex);
		if (is_tty())
		{
			clear_tty_line_locked();
			if (elapsed >= 0.5)
			{
				const auto line = this->unit_.empty()
					? std::format("[ INFO ][ progress ]: {} done ({}/{}, {})\n", this->label_, done, this->total_, format_duration(elapsed))
					: std::format("[ INFO ][ progress ]: {} done ({}/{} {}, {})\n", this->label_, done, this->total_, this->unit_, format_duration(elapsed));
				std::fwrite(line.data(), 1, line.size(), stdout);
				std::fflush(stdout);
			}
		}
		else if (elapsed >= 2.0)
		{
			const auto line = this->unit_.empty()
				? std::format("[ INFO ][ progress ]: {} 100% ({}/{}, {})\n", this->label_, done, this->total_, format_duration(elapsed))
				: std::format("[ INFO ][ progress ]: {} 100% ({}/{} {}, {})\n", this->label_, done, this->total_, this->unit_, format_duration(elapsed));
			std::fwrite(line.data(), 1, line.size(), stdout);
			std::fflush(stdout);
		}
	}

	void progress_bar::maybe_render(const bool force)
	{
		if (!this->active_ || this->finished_)
		{
			return;
		}

		const auto done = std::min(this->current_.load(std::memory_order_relaxed), this->total_);
		const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - this->start_).count();
		if (!force && !is_tty() && elapsed < 2.0)
		{
			return;
		}

		const auto pct = this->total_ > 0 ? static_cast<int>((done * 100ull) / this->total_) : 100;
		std::string eta_str;
		if (done > 0 && done < this->total_ && elapsed >= 0.5)
		{
			const auto eta = elapsed * (static_cast<double>(this->total_ - done) / static_cast<double>(done));
			eta_str = std::format(" | ETA {}", format_duration(eta));
		}

		std::lock_guard lock(g_progress_mutex);
		if (this->finished_)
		{
			return;
		}

		if (is_tty())
		{
			constexpr int bar_width = 24;
			const auto filled = std::clamp((pct * bar_width) / 100, 0, bar_width);
			std::string bar(static_cast<std::size_t>(bar_width), '.');
			for (int i = 0; i < filled; i++)
			{
				bar[static_cast<std::size_t>(i)] = '#';
			}

			auto line = this->unit_.empty()
				? std::format("[{}] {:3}% | {}/{} | {}{} | {}", bar, pct, done, this->total_, format_duration(elapsed), eta_str, this->label_)
				: std::format("[{}] {:3}% | {}/{} {} | {}{} | {}", bar, pct, done, this->total_, this->unit_, format_duration(elapsed), eta_str, this->label_);

			if (!this->detail_.empty() && line.size() < 96)
			{
				line += ": ";
				const auto avail = std::min<std::size_t>(this->detail_.size(), 110 - std::min<std::size_t>(line.size(), 110));
				line.append(this->detail_.data(), avail);
			}

			const auto prev_len = g_last_line_len;
			std::fwrite("\r", 1, 1, stdout);
			std::fwrite(line.data(), 1, line.size(), stdout);
			if (prev_len > line.size())
			{
				std::string pad(prev_len - line.size(), ' ');
				std::fwrite(pad.data(), 1, pad.size(), stdout);
			}
			std::fflush(stdout);
			g_last_line_len = line.size();
			g_tty_visible.store(true, std::memory_order_relaxed);
		}
		else
		{
			const auto line = this->unit_.empty()
				? std::format("[ INFO ][ progress ]: {}: {:3}% ({}/{}) | {}{}\n", this->label_, pct, done, this->total_, format_duration(elapsed), eta_str)
				: std::format("[ INFO ][ progress ]: {}: {:3}% ({}/{} {}) | {}{}\n", this->label_, pct, done, this->total_, this->unit_, format_duration(elapsed), eta_str);
			std::fwrite(line.data(), 1, line.size(), stdout);
			std::fflush(stdout);
		}
	}
}
