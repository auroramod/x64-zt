#pragma once

#include <iw7/common/sound_builder.hpp>

#include <set>
#include <unordered_set>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace sound
		{
			struct emitter
			{
				std::string kind;
				std::string origin;
				std::string angles = "( 0, 0, 0 )";
				std::string alias;
				std::string delay_min = "1";
				std::string delay_max = "2";
			};

			using alias_converter_t = zonetool::iw7::SndAliasList*(*)(const std::string& name, utils::memory::allocator& allocator);

			void set_alias_converter(alias_converter_t converter);

			std::vector<emitter> find_emitters(const std::string& createfx_source);
			std::string port_emitters(const std::vector<emitter>& emitters, const std::unordered_set<std::string>& aliases);

			zonetool::iw7::SndAliasList* convert(const std::string& name, utils::memory::allocator& allocator);
			const zonetool::iw7::SndAliasList* find(const std::string& name);
			std::unordered_set<std::string> dump_bank(const std::string& map, const std::set<std::string>& aliases,
				const zonetool::iw7::level_builder::stock_map& stock_map);
			void clear();
		}
	}
}
