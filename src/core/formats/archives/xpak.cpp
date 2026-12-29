#include <std_include.hpp>
#include "xpak.hpp"

#include <io/filesystem.hpp>
#include <log.hpp>
#include <progress.hpp>

#include <utils/cryptography.hpp>

#include <future>
#include <xxhash.h>

namespace zonetool::xpak
{
	namespace
	{
		std::uint64_t align(const std::uint64_t value, const std::uint64_t alignment)
		{
			return (value + alignment - 1) & ~(alignment - 1);
		}

		const std::array<char, 0x8000>& padding_bytes()
		{
			static const auto pad = []
			{
				std::array<char, 0x8000> buf{};
				buf.fill('\xA7');
				return buf;
			}();
			return pad;
		}

		void write_all(FILE* fp, const void* data, const std::size_t size)
		{
			if (size > 0 && std::fwrite(data, 1, size, fp) != size)
			{
				throw std::runtime_error("xpak write failed");
			}
		}

		void fill_to(FILE* fp, std::uint64_t& pos, const std::uint64_t end)
		{
			if (end <= pos)
			{
				return;
			}

			const auto& pad = padding_bytes();
			auto remaining = end - pos;
			while (remaining > 0)
			{
				const auto chunk = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, pad.size()));
				write_all(fp, pad.data(), chunk);
				remaining -= chunk;
			}
			pos = end;
		}

		file_header make_header(const file_type type, const std::uint16_t version, const std::uint64_t id)
		{
			file_header header{};
			header.magic = 'IPAK';
			header.version = version;
			header.headerVersion = 0x17;
			header.unknown8 = 1;
			header.type = type;
			header.id = id;
			return header;
		}

		void write_index(FILE* fp, std::uint64_t& pos, file_header& header, const std::vector<index_entry>& index)
		{
			const auto size = index.size() * sizeof(index_entry);
			header.index = {index.size(), pos, size};
			write_all(fp, index.data(), size);
			pos += size;

			const auto hash = XXH64(index.data(), size, 0);
			const auto digest = utils::cryptography::sha256::compute(reinterpret_cast<const std::uint8_t*>(&hash), sizeof(hash));
			std::memcpy(header.indexHash, digest.data(), sizeof(header.indexHash));
		}

		void finish_file(FILE* fp, std::uint64_t& pos, file_header& header)
		{
			fill_to(fp, pos, align(pos, 0x8000));
			header.fileSize = pos;
			_fseeki64(fp, 0, SEEK_SET);
			write_all(fp, &header, sizeof(header));
		}

		class xsub_writer
		{
		public:
			xsub_writer(const std::filesystem::path& path, const std::uint16_t number, const std::uint64_t id)
				: io_buffer_(4 * 1024 * 1024)
				, number_(number)
				, header_(make_header(XPAK_FILE_XSUB, 1, id))
			{
				if (_wfopen_s(&this->fp_, filesystem::long_path(path).c_str(), L"wb") != 0 || !this->fp_)
				{
					this->fp_ = nullptr;
					return;
				}

				setvbuf(this->fp_, this->io_buffer_.data(), _IOFBF, this->io_buffer_.size());
				write_all(this->fp_, &this->header_, sizeof(this->header_));
				this->pos_ = sizeof(this->header_);
				fill_to(this->fp_, this->pos_, 0x8000);
			}

			~xsub_writer()
			{
				if (this->fp_)
				{
					std::fclose(this->fp_);
					this->fp_ = nullptr;
				}
			}

			bool is_open() const
			{
				return this->fp_ != nullptr;
			}

			bool has_room(const std::size_t size) const
			{
				return this->index_.empty() || align(this->pos_, 0x80) + size <= 0x40000000;
			}

			index_entry add(const std::uint64_t key, const std::string& data)
			{
				fill_to(this->fp_, this->pos_, align(this->pos_, 0x80));

				index_entry entry{};
				entry.key = key;
				entry.storedSize = static_cast<std::uint32_t>(data.size());
				entry.location = (static_cast<std::uint32_t>(this->number_) << 23) | static_cast<std::uint32_t>(this->pos_ >> 7);
				entry.size = static_cast<std::uint32_t>(data.size());

				write_all(this->fp_, data.data(), data.size());
				this->pos_ += data.size();
				this->data_end_ = this->pos_;
				this->index_.emplace_back(entry);
				return entry;
			}

			void finish()
			{
				if (!this->fp_)
				{
					return;
				}

				this->header_.data = {this->index_.size(), 0x8000, this->data_end_ - 0x8000};
				fill_to(this->fp_, this->pos_, align(this->data_end_, 0x8000));
				write_index(this->fp_, this->pos_, this->header_, this->index_);
				finish_file(this->fp_, this->pos_, this->header_);
				std::fclose(this->fp_);
				this->fp_ = nullptr;
			}

		private:
			FILE* fp_{nullptr};
			std::vector<char> io_buffer_;
			std::uint64_t pos_{0};
			std::uint16_t number_;
			file_header header_;
			std::vector<index_entry> index_;
			std::uint64_t data_end_{0x8000};
		};
	}

	std::uint64_t make_key(const std::string_view data)
	{
		return XXH64(data.data(), data.size(), 0) & 0x7FFFFFFFFFFFFFFF;
	}

	std::string get_entry_name(const std::uint64_t key)
	{
		return std::format("xpak\\{:016x}.bin", key);
	}

	bool write(const std::filesystem::path& folder, const std::string& name, const std::vector<std::uint64_t>& keys, const entry_reader& read_entry,
		const write_settings& settings)
	{
		auto sorted_keys = keys;
		std::sort(sorted_keys.begin(), sorted_keys.end());
		sorted_keys.erase(std::unique(sorted_keys.begin(), sorted_keys.end()), sorted_keys.end());

		std::filesystem::create_directories(folder);

		std::vector<xsub_record> records;
		std::vector<index_entry> index;
		index.reserve(sorted_keys.size());
		std::unique_ptr<xsub_writer> xsub;

		struct batch_item
		{
			std::uint64_t key;
			std::optional<std::string> data;
		};

		constexpr std::size_t batch_budget = 64ull * 1024 * 1024;
		constexpr std::size_t batch_max_items = 256;

		auto read_batch = [&](const std::size_t start) -> std::pair<std::vector<batch_item>, std::size_t>
		{
			std::vector<batch_item> batch;
			std::size_t bytes = 0;
			std::size_t pos = start;
			while (pos < sorted_keys.size() && batch.size() < batch_max_items && (batch.empty() || bytes < batch_budget))
			{
				const auto key = sorted_keys[pos++];
				auto data = read_entry(key);
				if (data)
				{
					bytes += data->size();
				}
				batch.push_back({key, std::move(data)});
			}
			return {std::move(batch), pos};
		};

		progress_bar progress("Packing xpak " + name, sorted_keys.size(), "entries");

		std::future<std::pair<std::vector<batch_item>, std::size_t>> next_future;
		if (!sorted_keys.empty())
		{
			next_future = std::async(std::launch::async, read_batch, std::size_t{0});
		}

		while (next_future.valid())
		{
			auto [batch, next_pos] = next_future.get();
			if (next_pos < sorted_keys.size())
			{
				next_future = std::async(std::launch::async, read_batch, next_pos);
			}

			for (const auto& item : batch)
			{
				if (!item.data)
				{
					ZONETOOL_WARNING("xpak entry %016llX of \"%s\" is not found", item.key, name.data());
					progress.advance();
					continue;
				}

				if (!xsub || !xsub->has_room(item.data->size()))
				{
					if (xsub)
					{
						xsub->finish();
					}

					const auto number = static_cast<std::uint16_t>(records.size());
					const auto id = XXH64(name.data(), name.size(), number);
					xsub = std::make_unique<xsub_writer>(folder / std::format("{}-{:05}.xsub", name, number), number, id);
					if (!xsub->is_open())
					{
						ZONETOOL_ERROR("Cannot write the xsub files of \"%s\"", name.data());
						return false;
					}

					records.emplace_back(xsub_record{id, settings.xsub_flags, number});
				}

				index.emplace_back(xsub->add(item.key, *item.data));
				progress.advance();
			}
		}

		progress.finish();

		if (!xsub)
		{
			return false;
		}

		xsub->finish();

		FILE* xpak_fp = nullptr;
		const auto xpak_path = folder / (name + ".xpak");
		if (_wfopen_s(&xpak_fp, filesystem::long_path(xpak_path).c_str(), L"wb") != 0 || !xpak_fp)
		{
			ZONETOOL_ERROR("Cannot write \"%s.xpak\"", name.data());
			return false;
		}

		std::vector<char> xpak_buf(1024 * 1024);
		setvbuf(xpak_fp, xpak_buf.data(), _IOFBF, xpak_buf.size());
		const auto close_xpak = gsl::finally([&]
		{
			if (xpak_fp)
			{
				std::fclose(xpak_fp);
			}
		});

		auto header = make_header(XPAK_FILE_LOCAL, settings.version, records.front().id);
		header.xsubIndexBits = 9;
		header.xsubCount = static_cast<std::uint32_t>(records.size());
		for (auto* section : {&header.unknown7B8, &header.unknown7D0, &header.unknown7E8})
		{
			section->offset = ~0ull;
		}

		std::uint64_t pos = 0;
		write_all(xpak_fp, &header, sizeof(header));
		pos += sizeof(header);
		write_all(xpak_fp, records.data(), records.size() * sizeof(xsub_record));
		pos += records.size() * sizeof(xsub_record);
		fill_to(xpak_fp, pos, 0x8000);
		write_index(xpak_fp, pos, header, index);
		finish_file(xpak_fp, pos, header);

		ZONETOOL_INFO("xpak \"%s\" written with %zu entries in %zu xsub files", name.data(), index.size(), records.size());
		return true;
	}
}
