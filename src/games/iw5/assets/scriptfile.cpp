#include <std_include.hpp>
#include "scriptfile.hpp"

#include <utils/compression.hpp>
#include <utils/string.hpp>

namespace zonetool::iw5
{
	void scriptfile::read(zone_reader32& reader, ScriptFile* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);

		reader.push_stream(XFILE_BLOCK_SCRIPT);
		reader.read_array(asset->buffer, 0, asset->compressedLen);
		reader.pop_stream();

		reader.push_stream(XFILE_BLOCK_SCRIPT);
		reader.read_array(asset->bytecode, 0, asset->bytecodeLen);
		reader.pop_stream();

		reader.pop_stream();
	}

	std::vector<std::string> scriptfile::strings(const ScriptFile* asset)
	{
		const std::string compressed(reinterpret_cast<const char*>(asset->buffer.get()), asset->compressedLen);

		std::vector<std::string> result;
		for (const auto text : utils::compression::zlib::decompress(compressed) | std::views::split('\0'))
		{
			if (!text.empty())
			{
				result.push_back(utils::string::to_lower(std::string(text.begin(), text.end())));
			}
		}
		return result;
	}
}
