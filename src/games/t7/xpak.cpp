#include <std_include.hpp>
#include "t7.hpp"
#include "xpak.hpp"

#include <io/game_files.hpp>

#include <lz4.h>

namespace zonetool::t7::xpak
{
	namespace
	{
		struct entry
		{
			std::filesystem::path file;
			std::uint64_t offset;
			std::uint64_t size;
		};

		std::mutex mutex;
		std::unordered_map<std::uint64_t, std::vector<entry>> entries;
		bool loaded = false;

		void index_file(const std::filesystem::path& path)
		{
			XPakHeader header{};
			if (!game_files::read(path, 0, sizeof(header), &header) || header.magic != 0x4950414B)
			{
				ZONETOOL_WARNING("Skipping \"%s\": not an xpak", path.string().data());
				return;
			}

			std::vector<XPakHashEntry> hashes(header.hashCount);
			if (!game_files::read(path, header.hashOffset, hashes.size() * sizeof(XPakHashEntry), hashes.data()))
			{
				return;
			}

			for (const auto& hash : hashes)
			{
				entries[hash.key].emplace_back(path, header.dataOffset + hash.offset, hash.size & 0xFFFFFFFFFFFFFF);
			}
		}

		void load_index()
		{
			if (loaded)
			{
				return;
			}

			loaded = true;
			for (const auto& name : game_files::get().list(".xpak"))
			{
				index_file(game_files::get().path(name));
			}
		}

		std::vector<std::uint8_t> decode(const std::string& data, const std::size_t size)
		{
			std::vector<std::uint8_t> out(size);
			std::size_t pos = 0;
			std::size_t written = 0;

			while (pos + sizeof(XPakBlockHeader) <= data.size() && written < size)
			{
				XPakBlockHeader header{};
				std::memcpy(&header, data.data() + pos, sizeof(header));
				pos += sizeof(header);

				if (header.count > std::size(header.commands))
				{
					break;
				}

				for (auto i = 0u; i < header.count && written < size; i++)
				{
					const std::size_t block_size = header.commands[i] & 0xFFFFFF;
					const auto type = static_cast<XPakBlockType>(header.commands[i] >> 24);
					if (pos + block_size > data.size())
					{
						return {};
					}

					const auto* block = data.data() + pos;
					const auto remaining = size - written;
					if (type == XPAK_BLOCK_LZ4)
					{
						const auto result = LZ4_decompress_safe(block, reinterpret_cast<char*>(out.data() + written),
							static_cast<int>(block_size), static_cast<int>(remaining));
						if (result <= 0)
						{
							return {};
						}

						written += result;
					}
					else if (type == XPAK_BLOCK_RAW)
					{
						const auto count = std::min(block_size, remaining);
						std::memcpy(out.data() + written, block, count);
						written += count;
					}

					pos += block_size;
				}

				pos = (pos + 0x7F) & ~std::size_t(0x7F);
			}

			out.resize(written);
			return out;
		}
	}

	std::vector<std::uint8_t> read(const std::uint64_t key, const std::size_t size)
	{
		std::vector<entry> candidates;
		{
			std::lock_guard _(mutex);
			load_index();
			if (const auto found = entries.find(key); found != entries.end())
			{
				candidates = found->second;
			}
		}

		for (const auto& candidate : candidates)
		{
			std::string data(candidate.size, '\0');
			if (!game_files::read(candidate.file, candidate.offset, data.size(), data.data()))
			{
				continue;
			}

			if (auto pixels = decode(data, size); pixels.size() == size)
			{
				return pixels;
			}
		}

		return {};
	}

	void clear()
	{
		std::lock_guard _(mutex);
		entries.clear();
		loaded = false;
	}
}
