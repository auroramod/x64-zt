#include <std_include.hpp>
#include "include.hpp"

#include <utils/string.hpp>

#include <xsk/gsc/engine/iw5_pc.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace
	{
		source_game active_source_game = source_game::iw5;
	}

	source_game current_source_game()
	{
		return active_source_game;
	}

	void set_source_game(const source_game game)
	{
		active_source_game = game;
	}

	std::string get_game_suffix()
	{
		switch (active_source_game)
		{
		case source_game::iw3:
			return "_iw3";
		case source_game::iw4:
			return "_iw4";
		default:
			return "_iw5";
		}
	}

	std::string convert_mapents_ids(const std::string& source)
	{
		static const auto context = []
		{
			auto result = std::make_unique<xsk::gsc::iw5_pc::context>(xsk::gsc::instance::server);
			result->init(xsk::gsc::build::prod, {});
			return result;
		}();

		static const std::regex expr(R"~((.+) "(.*)")~");

		std::string out_buffer;
		for (const auto& line : utils::string::split(source, '\n'))
		{
			std::smatch match{};
			if (!line.starts_with("0 ") && std::regex_search(line, match, expr))
			{
				const auto id = std::atoi(match[1].str().data());
				const auto key = context->token_name(static_cast<std::uint16_t>(id));
				if (!key.starts_with("_id_"))
				{
					out_buffer.append(std::format("\"{}\" \"{}\"\n", key, match[2].str()));
				}
				else
				{
					out_buffer.append("//" + line + "\n");
				}
				continue;
			}

			out_buffer.append(line + "\n");
		}

		return out_buffer;
	}
}
