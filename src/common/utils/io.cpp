#include "io.hpp"
#include "win_include.hpp"
#include <algorithm>
#include <fstream>

namespace utils::io
{
	namespace
	{
		std::wstring to_wide_path(const std::string& file)
		{
			if (file.empty())
			{
				return {};
			}

			const auto len = MultiByteToWideChar(CP_ACP, 0, file.data(), static_cast<int>(file.size()), nullptr, 0);
			std::wstring wide(static_cast<std::size_t>(len), L'\0');
			if (len > 0)
			{
				MultiByteToWideChar(CP_ACP, 0, file.data(), static_cast<int>(file.size()), wide.data(), len);
			}

			if (wide.size() >= 240 && !wide.starts_with(LR"(\\?\)"))
			{
				wide = LR"(\\?\)" + std::filesystem::absolute(std::filesystem::path(wide)).lexically_normal().wstring();
			}

			return wide;
		}
	}

	bool remove_file(const std::string& file)
	{
		return DeleteFileA(file.data()) == TRUE;
	}

	bool move_file(const std::string& src, const std::string& target)
	{
		return MoveFileA(src.data(), target.data()) == TRUE;
	}

	bool file_exists(const std::string& file)
	{
		const auto attrs = GetFileAttributesA(file.data());
		return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
	}

	bool write_file_bytes(const std::string& file, const void* data, const size_t size, const bool append)
	{
		const auto wide = to_wide_path(file);
		const DWORD creation = append ? OPEN_ALWAYS : CREATE_ALWAYS;
		const DWORD access = append ? FILE_APPEND_DATA : GENERIC_WRITE;

		auto handle = CreateFileW(wide.c_str(), access, FILE_SHARE_READ, nullptr, creation,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
		if (handle == INVALID_HANDLE_VALUE)
		{
			const auto pos = file.find_last_of("/\\");
			if (pos != std::string::npos)
			{
				create_directory(file.substr(0, pos));
			}

			handle = CreateFileW(wide.c_str(), access, FILE_SHARE_READ, nullptr, creation,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
		}

		if (handle == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		if (!append && size >= 65536)
		{
			LARGE_INTEGER target_size{};
			target_size.QuadPart = static_cast<LONGLONG>(size);
			if (SetFilePointerEx(handle, target_size, nullptr, FILE_BEGIN))
			{
				SetEndOfFile(handle);
				LARGE_INTEGER zero{};
				SetFilePointerEx(handle, zero, nullptr, FILE_BEGIN);
			}
		}

		const auto* ptr = static_cast<const std::uint8_t*>(data);
		size_t remaining = size;
		bool ok = true;
		while (remaining > 0)
		{
			const auto chunk = static_cast<DWORD>(std::min<size_t>(remaining, 0x7FFFF000u));
			DWORD written = 0;
			if (!WriteFile(handle, ptr, chunk, &written, nullptr) || written != chunk)
			{
				ok = false;
				break;
			}
			ptr += written;
			remaining -= written;
		}

		CloseHandle(handle);
		return ok;
	}

	bool write_file(const std::string& file, const std::string& data, const bool append)
	{
		return write_file_bytes(file, data.data(), data.size(), append);
	}

	std::string read_file(const std::string& file)
	{
		std::string data;
		read_file(file, &data);
		return data;
	}

	bool read_file(const std::string& file, std::string* data)
	{
		if (!data) return false;
		data->clear();

		const auto wide = to_wide_path(file);
		const auto handle = CreateFileW(wide.c_str(), GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
		if (handle == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		LARGE_INTEGER file_size_li{};
		if (!GetFileSizeEx(handle, &file_size_li) || file_size_li.QuadPart < 0)
		{
			CloseHandle(handle);
			return false;
		}

		const auto total = static_cast<size_t>(file_size_li.QuadPart);
		data->resize(total);

		auto* ptr = reinterpret_cast<std::uint8_t*>(data->data());
		size_t remaining = total;
		bool ok = true;
		while (remaining > 0)
		{
			const auto chunk = static_cast<DWORD>(std::min<size_t>(remaining, 0x7FFFF000u));
			DWORD bytes_read = 0;
			if (!ReadFile(handle, ptr, chunk, &bytes_read, nullptr) || bytes_read == 0)
			{
				ok = false;
				break;
			}
			ptr += bytes_read;
			remaining -= bytes_read;
		}

		CloseHandle(handle);
		if (!ok)
		{
			data->clear();
		}
		return ok;
	}

	size_t file_size(const std::string& file)
	{
		WIN32_FILE_ATTRIBUTE_DATA data{};
		if (GetFileAttributesExA(file.data(), GetFileExInfoStandard, &data)
			&& !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			return (static_cast<size_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
		}

		return 0;
	}

	bool hardlink_or_copy(const std::filesystem::path& src, const std::filesystem::path& target)
	{
		std::error_code ec;
		if (target.has_parent_path())
		{
			std::filesystem::create_directories(target.parent_path(), ec);
		}

		DeleteFileW(target.c_str());
		if (CreateHardLinkW(target.c_str(), src.c_str(), nullptr))
		{
			return true;
		}

		return CopyFileW(src.c_str(), target.c_str(), FALSE) != 0;
	}

	bool create_directory(const std::string& directory)
	{
		return std::filesystem::create_directories(directory);
	}

	bool directory_exists(const std::string& directory)
	{
		return std::filesystem::is_directory(directory);
	}

	bool directory_is_empty(const std::string& directory)
	{
		return std::filesystem::is_empty(directory);
	}

	bool remove_directory(const std::string& directory)
	{
		return std::filesystem::remove_all(directory);
	}

	std::vector<std::string> list_files(const std::string& directory, bool recursive)
	{
		std::vector<std::string> files;

		if (recursive)
		{
			for (auto& file : std::filesystem::recursive_directory_iterator(directory))
			{
				if (file.is_regular_file())
				{
					files.push_back(file.path().generic_string());
				}
			}

			return files;
		}

		for (auto& file : std::filesystem::directory_iterator(directory))
		{
			files.push_back(file.path().generic_string());
		}

		return files;
	}

	void copy_folder(const std::filesystem::path& src, const std::filesystem::path& target)
	{
		std::filesystem::copy(src, target,
		                      std::filesystem::copy_options::overwrite_existing |
		                      std::filesystem::copy_options::recursive);
	}
}
