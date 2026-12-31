#include <std_include.hpp>
#include "oodle.hpp"

#include <utils/flags.hpp>
#include <utils/string.hpp>

namespace zonetool::xfile::oodle
{
	namespace
	{
		using decompress_function = std::intptr_t(__stdcall*)(const void* source, std::intptr_t source_size, void* destination,
			std::intptr_t destination_size, int fuzz_safe, int check_crc, int verbosity, void* dictionary_base,
			std::intptr_t dictionary_size, void* callback, void* callback_data, void* decoder_memory,
			std::intptr_t decoder_memory_size, int thread_phase);

		using compress_function = std::intptr_t(__stdcall*)(int compressor, const void* source, std::intptr_t source_size,
			void* destination, int level, const void* options, const void* dictionary_base, const void* long_range_matcher,
			void* scratch_memory, std::intptr_t scratch_size);

		using scratch_bound_function = std::intptr_t(__stdcall*)(int compressor, int level, std::intptr_t raw_size, const void* options);

		enum compressor
		{
			compressor_kraken = 8,
		};

		enum compression_level
		{
			compression_level_super_fast = 1,
			compression_level_very_fast = 2,
			compression_level_fast = 3,
			compression_level_normal = 4,
			compression_level_optimal = 5,
			compression_level_optimal2 = 6,
		};

		int resolve_compression_level()
		{
			if (const auto level = utils::flags::get_flag("compression"))
			{
				const auto lower = utils::string::to_lower(*level);
				if (lower == "superfast" || lower == "1") return compression_level_super_fast;
				if (lower == "veryfast" || lower == "2") return compression_level_very_fast;
				if (lower == "fast" || lower == "3") return compression_level_fast;
				if (lower == "normal" || lower == "4") return compression_level_normal;
				if (lower == "optimal" || lower == "5") return compression_level_optimal;
				if (lower == "optimal2" || lower == "6") return compression_level_optimal2;
			}

			if (utils::flags::has_flag("fast"))
			{
				return compression_level_super_fast;
			}

			if (utils::flags::has_flag("optimal"))
			{
				return compression_level_optimal;
			}

			return compression_level_fast;
		}

		decompress_function decompress_ = nullptr;
		compress_function compress_ = nullptr;
		scratch_bound_function scratch_bound_ = nullptr;
	}

	namespace
	{
		std::filesystem::path get_exe_folder()
		{
			std::wstring path(MAX_PATH, L'\0');
			path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
			return std::filesystem::path(path).parent_path();
		}

		bool load_library(const std::filesystem::path& folder)
		{
			for (const auto& entry : std::filesystem::directory_iterator(folder))
			{
				const auto name = entry.path().filename().string();
				if (!name.starts_with("oo2core_") || !name.ends_with("_win64.dll"))
				{
					continue;
				}

				const auto library = LoadLibraryW(entry.path().wstring().data());
				if (!library)
				{
					continue;
				}

				decompress_ = reinterpret_cast<decompress_function>(GetProcAddress(library, "OodleLZ_Decompress"));
				compress_ = reinterpret_cast<compress_function>(GetProcAddress(library, "OodleLZ_Compress"));
				scratch_bound_ = reinterpret_cast<scratch_bound_function>(GetProcAddress(library, "OodleLZ_GetCompressScratchMemBound"));
				if (decompress_ && compress_)
				{
					return true;
				}
			}

			return false;
		}
	}

	void load(const std::filesystem::path& game_folder)
	{
		if (decompress_ || load_library(game_folder) || load_library(get_exe_folder()))
		{
			return;
		}

		throw std::runtime_error(std::format("cannot find the Oodle library (oo2core_*_win64.dll) in {} or next to zonetool.exe",
			game_folder.string()));
	}

	void decompress(const std::string_view source, char* destination, const std::size_t size)
	{
		if (!decompress_)
		{
			throw std::runtime_error("the Oodle library is not loaded");
		}

		const auto result = decompress_(source.data(), static_cast<std::intptr_t>(source.size()), destination,
			static_cast<std::intptr_t>(size), 1, 0, 0, nullptr, 0, nullptr, nullptr, nullptr, 0, 3);
		if (result != static_cast<std::intptr_t>(size))
		{
			throw std::runtime_error("oodle block failed");
		}
	}

	std::string compress(const std::string_view source)
	{
		if (!compress_)
		{
			throw std::runtime_error("the Oodle library is not loaded");
		}

		static const auto level = resolve_compression_level();
		void* scratch_ptr = nullptr;
		std::intptr_t scratch_size = 0;
		if (scratch_bound_)
		{
			const auto needed = scratch_bound_(compressor_kraken, level, static_cast<std::intptr_t>(source.size()), nullptr);
			if (needed > 0)
			{
				thread_local std::vector<std::uint8_t> scratch;
				if (scratch.size() < static_cast<std::size_t>(needed))
				{
					scratch.resize(static_cast<std::size_t>(needed));
				}
				scratch_ptr = scratch.data();
				scratch_size = static_cast<std::intptr_t>(scratch.size());
			}
		}

		std::string destination(source.size() + 0x1000, '\0');
		const auto size = compress_(compressor_kraken, source.data(), static_cast<std::intptr_t>(source.size()), destination.data(),
			level, nullptr, nullptr, nullptr, scratch_ptr, scratch_size);
		if (size <= 0)
		{
			throw std::runtime_error("oodle compression failed");
		}

		destination.resize(size);
		return destination;
	}
}
