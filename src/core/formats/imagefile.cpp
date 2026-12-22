#include <std_include.hpp>

#include "imagefile.hpp"

#include <utils/flags.hpp>

namespace zonetool::imagefile
{
	namespace
	{
		std::string get_reusable_streams_path(const std::string& fastfile)
		{
			return filesystem::get_cache_path(fastfile + ".pak.streams");
		}
	}

	std::optional<std::vector<XStreamFile>> find_reusable_streams(const std::string& fastfile, const std::string& pak_path, const std::uint64_t inputs)
	{
		std::string data;
		if (utils::flags::has_flag("no_cache") || !utils::io::read_file(get_reusable_streams_path(fastfile), &data)
			|| data.size() < sizeof(reusable_streams_header) || (data.size() - sizeof(reusable_streams_header)) % sizeof(XStreamFile))
		{
			return {};
		}

		const auto header = reinterpret_cast<const reusable_streams_header*>(data.data());
		if (header->inputs != inputs || header->pak != fingerprint().add_file_stamp(pak_path).value())
		{
			return {};
		}

		std::vector<XStreamFile> streams((data.size() - sizeof(reusable_streams_header)) / sizeof(XStreamFile));
		std::memcpy(streams.data(), data.data() + sizeof(reusable_streams_header), streams.size() * sizeof(XStreamFile));
		return streams;
	}

	pak_writer::pak_writer(const std::string& pak_path, const XPakHeader& placeholder_header)
		: io_buffer_(4 * 1024 * 1024)
	{
		const auto path = std::filesystem::path(pak_path);
		if (path.has_parent_path())
		{
			filesystem::create_directory(path.parent_path().string());
		}

		if (_wfopen_s(&this->fp_, filesystem::long_path(path).c_str(), L"wb") != 0 || !this->fp_)
		{
			throw std::runtime_error(std::format("failed to open imagefile \"{}\" for writing", pak_path));
		}

		setvbuf(this->fp_, this->io_buffer_.data(), _IOFBF, this->io_buffer_.size());
		fwrite(&placeholder_header, sizeof(XPakHeader), 1, this->fp_);
		this->offset_ = sizeof(XPakHeader);
		sha256_init(&this->sha_state_);
	}

	pak_writer::~pak_writer()
	{
		if (this->fp_)
		{
			fclose(this->fp_);
			this->fp_ = nullptr;
		}
	}

	std::pair<std::uint64_t, std::uint64_t> pak_writer::append(const void* data, const std::size_t size)
	{
		const auto start = this->offset_;
		if (size > 0)
		{
			const auto* bytes = static_cast<const unsigned char*>(data);
			std::size_t remaining = size;
			while (remaining > 0)
			{
				const auto chunk = static_cast<unsigned long>(std::min<std::size_t>(remaining, 0x40000000u));
				sha256_process(&this->sha_state_, bytes, chunk);
				bytes += chunk;
				remaining -= chunk;
			}

			fwrite(data, 1, size, this->fp_);
			this->offset_ += size;
		}

		return {start, this->offset_};
	}

	void pak_writer::finish(XPakHeader header)
	{
		if (!this->fp_)
		{
			return;
		}

		sha256_done(&this->sha_state_, header.hash.bytes);
		_fseeki64(this->fp_, 0, SEEK_SET);
		fwrite(&header, sizeof(XPakHeader), 1, this->fp_);
		fclose(this->fp_);
		this->fp_ = nullptr;
	}

	void save_reusable_streams(const std::string& fastfile, const std::string& pak_path, const std::uint64_t inputs, const std::vector<XStreamFile>& streams)
	{
		const reusable_streams_header header{inputs, fingerprint().add_file_stamp(pak_path).value()};
		std::string data(reinterpret_cast<const char*>(&header), sizeof(header));
		data.append(reinterpret_cast<const char*>(streams.data()), streams.size() * sizeof(XStreamFile));
		utils::io::write_file(get_reusable_streams_path(fastfile), data);
	}
}
