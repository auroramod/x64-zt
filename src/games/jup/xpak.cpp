#include <std_include.hpp>
#include "xpak.hpp"
#include "structs.hpp"

#include <shared_mutex>
#include <formats/archives/xpak.hpp>
#include <io/filesystem.hpp>
#include <io/game_files.hpp>
#include <io/output_cache.hpp>
#include <log.hpp>
#include <utils/flags.hpp>
#include <utils/io.hpp>
#include <xfile/oodle.hpp>

namespace zonetool::jup::xpak
{
	namespace
	{
		struct entry_location
		{
			std::uint64_t key;
			std::uint64_t offset;
			std::uint32_t stored_size;
			std::uint32_t size;
			std::uint32_t xsub_index;
			bool compressed;
		};

		struct entry_index
		{
			std::vector<std::string> xsubs;
			std::vector<entry_location> entries;
		};

		entry_index load_index()
		{
			const auto& files = game_files::get();

			entry_index index;
			for (const auto& pak : files.list(".xpak"))
			{
				XPakFileHeader header{};
				if (!files.read(pak, 0, sizeof(header), &header) || header.magic != 'IPAK' || (header.type != XPAK_FILE_LOCAL && header.type != XPAK_FILE_CACHE)
					|| !header.index.count)
				{
					continue;
				}

				std::vector<XPakIndexEntry> entries(header.index.count);
				if (header.index.size != entries.size() * sizeof(XPakIndexEntry)
					|| !files.read(pak, header.index.offset, entries.size() * sizeof(XPakIndexEntry), entries.data()))
				{
					ZONETOOL_ERROR("Cannot read the index of \"%s\"", pak.data());
					continue;
				}

				const auto base = pak.substr(0, pak.size() - std::strlen(".xpak"));
				const auto offset_bits = 32 - header.xsubIndexBits;
				index.entries.reserve(index.entries.size() + entries.size());

				if (header.type == XPAK_FILE_CACHE)
				{
					const auto file_index = static_cast<std::uint32_t>(index.xsubs.size());
					index.xsubs.emplace_back(base + ".xpakdata");
					for (const auto& entry : entries)
					{
						if (!entry.location)
						{
							continue;
						}

						index.entries.push_back(entry_location{
							entry.key,
							static_cast<std::uint64_t>(entry.location) << 7,
							entry.storedSize,
							entry.size,
							file_index,
							entry.compressed != 0,
						});
					}
					continue;
				}

				std::unordered_map<std::uint32_t, std::uint32_t> xsub_map;
				const auto offset_mask = (1u << offset_bits) - 1;
				for (const auto& entry : entries)
				{
					if (!entry.location)
					{
						continue;
					}

					const auto xsub = entry.location >> offset_bits;
					auto [it, inserted] = xsub_map.try_emplace(xsub, 0u);
					if (inserted)
					{
						it->second = static_cast<std::uint32_t>(index.xsubs.size());
						index.xsubs.emplace_back(std::format("{}-{:05}.xsub", base, xsub));
					}

					const auto offset = static_cast<std::uint64_t>(entry.location & offset_mask) << 7;
					index.entries.push_back(entry_location{
						entry.key,
						offset,
						entry.storedSize,
						entry.size,
						it->second,
						entry.compressed != 0,
					});
				}
			}

			std::stable_sort(index.entries.begin(), index.entries.end(),
				[](const entry_location& a, const entry_location& b) { return a.key < b.key; });

			ZONETOOL_INFO("Loaded %zu xpak entries", index.entries.size());
			return index;
		}

		std::shared_ptr<const entry_index> get_index()
		{
			static std::shared_mutex mutex;
			static std::uint64_t cached_id = 0;
			static std::shared_ptr<const entry_index> cached;

			const auto id = game_files::get().id();
			{
				std::shared_lock lock(mutex);
				if (cached && cached_id == id)
				{
					return cached;
				}
			}

			std::unique_lock lock(mutex);
			if (!cached || cached_id != id)
			{
				cached = std::make_shared<entry_index>(load_index());
				cached_id = id;
			}
			return cached;
		}

		constexpr std::size_t record_chunk_size = 0x100000;

		bool has_valid_chunks(const std::uint64_t key, const std::string_view data)
		{
			for (std::size_t offset = 0; offset < data.size(); offset += record_chunk_size)
			{
				const auto chunk = data.substr(offset, record_chunk_size);
				const auto header = reinterpret_cast<const XSubRecordHeader*>(chunk.data());
				if (chunk.size() < sizeof(XSubRecordHeader) || header->magic != 0xF01D || header->key != key)
				{
					return false;
				}
			}

			return !data.empty();
		}

		void decompress_chunk(const std::uint64_t key, const std::string_view data, std::string& output)
		{
			if (data.size() < sizeof(XSubRecordHeader))
			{
				throw std::runtime_error("xsub record is too small");
			}

			const auto header = reinterpret_cast<const XSubRecordHeader*>(data.data());
			if (header->magic != 0xF01D || header->key != key)
			{
				throw std::runtime_error("xsub record has a bad header");
			}

			const auto blocks = reinterpret_cast<const XSubBlock*>(data.data() + sizeof(XSubRecordHeader));
			if (sizeof(XSubRecordHeader) + header->blockCount * sizeof(XSubBlock) > data.size())
			{
				throw std::runtime_error("xsub record blocks are out of bounds");
			}

			for (auto i = 0u; i < header->blockCount; i++)
			{
				const auto& block = blocks[i];
				if (block.type != XSUB_BLOCK_OODLE)
				{
					throw std::runtime_error(std::format("unsupported xsub block type {}", static_cast<int>(block.type)));
				}

				if (static_cast<std::size_t>(block.dataOffset) + block.compressedSize > data.size()
					|| static_cast<std::size_t>(block.outputOffset) + block.size > output.size())
				{
					throw std::runtime_error("xsub block is out of bounds");
				}

				xfile::oodle::decompress(std::string_view(data.data() + block.dataOffset, block.compressedSize), output.data() + block.outputOffset,
					block.size);
			}
		}

		void decompress_record(const std::uint64_t key, const std::string_view data, std::string& output)
		{
			for (std::size_t offset = 0; offset < data.size(); offset += record_chunk_size)
			{
				decompress_chunk(key, data.substr(offset, record_chunk_size), output);
			}
		}

		std::unordered_map<std::uint64_t, std::string>& get_build_entries()
		{
			static std::unordered_map<std::uint64_t, std::string> entries;
			return entries;
		}

		std::vector<std::filesystem::path> get_written_files(const std::filesystem::path& folder, const std::string& zone_name)
		{
			const auto xpak = folder / (zone_name + ".xpak");
			zonetool::xpak::file_header header{};
			std::ifstream stream(xpak, std::ios::binary);
			if (!stream.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.magic != 'IPAK')
			{
				return {};
			}

			std::vector<std::filesystem::path> files{xpak};
			for (auto i = 0u; i < header.xsubCount; i++)
			{
				files.emplace_back(folder / std::format("{}-{:05}.xsub", zone_name, i));
			}

			return files;
		}

		std::optional<std::string> read_build_entry(const std::uint64_t key)
		{
			std::string data;
			if (!utils::io::read_file(get_build_entries().at(key), &data))
			{
				return {};
			}

			return data;
		}
	}

	std::optional<std::string> read(const std::uint64_t key)
	{
		if (const auto& passthrough = game_files::get_passthrough_xpak_folder(); !passthrough.empty())
		{
			std::string raw;
			if (utils::io::read_file((passthrough / zonetool::xpak::get_entry_name(key)).string(), &raw))
			{
				return raw;
			}
		}

		const auto index = get_index();
		const auto begin = std::lower_bound(index->entries.begin(), index->entries.end(), key,
			[](const entry_location& e, const std::uint64_t k) { return e.key < k; });
		for (auto location = begin; location != index->entries.end() && location->key == key; ++location)
		{
			const auto& entry = *location;
			const auto& xsub = index->xsubs[entry.xsub_index];
			std::string data(entry.stored_size, '\0');
			if (!game_files::get().read(xsub, entry.offset, data.size(), data.data()))
			{
				continue;
			}

			if (!entry.compressed)
			{
				data.resize(std::min<std::size_t>(data.size(), entry.size));
				return data;
			}

			if (!has_valid_chunks(key, data))
			{
				ZONETOOL_WARNING("xpak entry %016llX is stale in \"%s\"", key, xsub.data());
				continue;
			}

			std::string output(entry.size, '\0');
			decompress_record(key, data, output);
			return output;
		}

		return {};
	}

	void add_build_entry(const std::uint64_t key)
	{
		const auto name = zonetool::xpak::get_entry_name(key);
		const auto folder = key ? filesystem::get_file_path(name) : std::string{};
		if (!folder.empty())
		{
			get_build_entries().try_emplace(key, folder + name);
		}
	}

	void write_build_entries(const std::string& zone_name)
	{
		auto& entries = get_build_entries();
		if (!entries.empty() && !utils::flags::has_flag("skip_xpak_pack"))
		{
			std::vector<std::uint64_t> keys;
			for (const auto& [key, path] : entries)
			{
				keys.emplace_back(key);
			}

			std::sort(keys.begin(), keys.end());

			fingerprint inputs;
			inputs.add_value(cache_revision::jup_xpak).add(zone_name);
			for (const auto key : keys)
			{
				inputs.add_value(key).add_file_stamp(entries.at(key));
			}

			const std::filesystem::path folder = filesystem::get_output_path();
			output_cache cache(filesystem::get_cache_path(zone_name + ".xpak.cache"));
			const auto outputs = get_written_files(folder, zone_name);
			if (!outputs.empty() && std::ranges::all_of(outputs, [&](const auto& output) { return cache.is_current(output, inputs.value()); }))
			{
				ZONETOOL_INFO("xpak \"%s\" is current, %zu entries reused", zone_name.data(), keys.size());
			}
			else if (zonetool::xpak::write(folder, zone_name, keys, read_build_entry, {3, 1}))
			{
				for (const auto& output : get_written_files(folder, zone_name))
				{
					cache.update(output, inputs.value());
				}

				cache.save();
			}
		}

		entries.clear();
	}
}
