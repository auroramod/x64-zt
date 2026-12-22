#pragma once

#include "../zonetool.hpp"
#include "compression.hpp"

#include <io/output_cache.hpp>

#include <utils/string.hpp>
#include <utils/flags.hpp>
#include <utils/io.hpp>
#include <utils/cryptography.hpp>

namespace zonetool::imagefile
{
	struct reusable_streams_header
	{
		std::uint64_t inputs;
		std::uint64_t pak;
	};

	std::optional<std::vector<XStreamFile>> find_reusable_streams(const std::string& fastfile, const std::string& pak_path, std::uint64_t inputs);
	void save_reusable_streams(const std::string& fastfile, const std::string& pak_path, std::uint64_t inputs, const std::vector<XStreamFile>& streams);

	class pak_writer
	{
	public:
		pak_writer(const std::string& pak_path, const XPakHeader& placeholder_header);
		~pak_writer();

		pak_writer(const pak_writer&) = delete;
		pak_writer& operator=(const pak_writer&) = delete;

		std::pair<std::uint64_t, std::uint64_t> append(const void* data, std::size_t size);
		void finish(XPakHeader header);

	private:
		FILE* fp_{};
		std::vector<char> io_buffer_;
		hash_state sha_state_{};
		std::uint64_t offset_{};
	};

	template <typename T>
	bool has_new_stream(const T* image, const int stream)
	{
		return !image->image_stream_files[stream] && image->image_stream_blocks_paths[stream].has_value();
	}

	template <typename T>
	std::uint64_t get_stream_inputs(const std::vector<T*>& images, const std::uint16_t index, const int ff_version)
	{
		fingerprint result;
		result.add_value(cache_revision::pak_streams).add_value(index).add_value(ff_version);
		for (auto i = 0; i < 4; i++)
		{
			for (const auto& image : images)
			{
				result.add_value(has_new_stream(image, i));
				if (has_new_stream(image, i))
				{
					result.add_file_stamp(image->image_stream_blocks_paths[i].value());
				}
			}
		}

		return result.value();
	}

	template <typename T>
	bool reuse_streams(const std::vector<T*>& images, const std::vector<XStreamFile>& streams, zone_memory* mem)
	{
		std::size_t count{};
		for (auto i = 0; i < 4; i++)
		{
			count += std::ranges::count_if(images, [&](const T* image) { return has_new_stream(image, i); });
		}

		if (count != streams.size())
		{
			return false;
		}

		auto stream = streams.begin();
		for (auto i = 0; i < 4; i++)
		{
			for (const auto& image : images)
			{
				if (image->image_stream_files[i])
				{
					continue;
				}

				image->image_stream_files[i] = mem->allocate<XStreamFile>();
				if (image->image_stream_blocks_paths[i].has_value())
				{
					*image->image_stream_files[i] = *stream++;
				}
			}
		}

		return true;
	}

	template <typename T>
	void generate(const std::string& fastfile, std::uint16_t index, int ff_version, const std::string& ff_header,
		std::vector<T*> images, zone_memory* mem)
	{
		if (images.size() == 0)
		{
			return;
		}

		const auto pak_path = filesystem::get_output_path() + fastfile + ".pak";
		const auto inputs = get_stream_inputs(images, index, ff_version);
		if (const auto streams = find_reusable_streams(fastfile, pak_path, inputs); streams && reuse_streams(images, *streams, mem))
		{
			ZONETOOL_INFO("Streamed images are unchanged, reusing \"%s\"", pak_path.data());
			return;
		}

		struct stream_job
		{
			T* image;
			int stream;
			std::string path;
		};

		std::vector<stream_job> jobs;
		for (auto i = 0; i < 4; i++)
		{
			for (const auto& image : images)
			{
				if (image->image_stream_files[i])
				{
					continue;
				}

				image->image_stream_files[i] = mem->allocate<XStreamFile>();
				if (image->image_stream_blocks_paths[i].has_value())
				{
					jobs.push_back({image, i, image->image_stream_blocks_paths[i].value()});
				}
			}
		}

		ZONETOOL_INFO("Compressing and writing imagefile (%zu streams)...", jobs.size());

		XPakHeader header{};
		std::memcpy(&header.header, ff_header.data(), ff_header.size());
		header.version = ff_version;

		pak_writer writer(pak_path, header);
		std::vector<XStreamFile> written_streams;
		written_streams.reserve(jobs.size());

		constexpr std::size_t max_batch_bytes = 128ull * 1024 * 1024;
		constexpr std::size_t max_batch_items = 256;
		const auto worker_count = std::max(1u, utils::flags::get_thread_count());

		std::size_t cursor = 0;
		while (cursor < jobs.size())
		{
			std::vector<std::string> raw_blocks;
			std::vector<std::size_t> batch_indices;
			std::size_t batch_bytes = 0;

			while (cursor < jobs.size() && batch_indices.size() < max_batch_items
				&& (batch_indices.empty() || batch_bytes < max_batch_bytes))
			{
				auto raw = utils::io::read_file(jobs[cursor].path);
				batch_bytes += raw.size();
				raw_blocks.emplace_back(std::move(raw));
				batch_indices.push_back(cursor);
				cursor++;
			}

			std::vector<std::string> compressed_blocks(batch_indices.size());
			const auto threads_to_use = std::min<std::size_t>(worker_count, batch_indices.size());
			if (threads_to_use <= 1)
			{
				for (std::size_t i = 0; i < batch_indices.size(); i++)
				{
					compressed_blocks[i] = compression::lz4::compress_lz4_block(raw_blocks[i]);
					raw_blocks[i].clear();
					raw_blocks[i].shrink_to_fit();
				}
			}
			else
			{
				std::atomic_size_t next_idx{0};
				std::vector<std::thread> workers;
				workers.reserve(threads_to_use);
				for (std::size_t t = 0; t < threads_to_use; t++)
				{
					workers.emplace_back([&]
					{
						for (;;)
						{
							const auto i = next_idx.fetch_add(1, std::memory_order_relaxed);
							if (i >= batch_indices.size())
							{
								break;
							}
							compressed_blocks[i] = compression::lz4::compress_lz4_block(raw_blocks[i]);
							raw_blocks[i].clear();
							raw_blocks[i].shrink_to_fit();
						}
					});
				}
				for (auto& worker : workers)
				{
					worker.join();
				}
			}

			for (std::size_t i = 0; i < batch_indices.size(); i++)
			{
				const auto& job = jobs[batch_indices[i]];
				const auto& data = compressed_blocks[i];
				const auto [offset, offset_end] = writer.append(data.data(), data.size());

				auto* stream_file = job.image->image_stream_files[job.stream];
				stream_file->fileIndex = index;
				stream_file->offset = offset;
				stream_file->offsetEnd = offset_end;
				written_streams.emplace_back(*stream_file);
			}
		}

		writer.finish(header);
		save_reusable_streams(fastfile, pak_path, inputs, written_streams);
	}
}
