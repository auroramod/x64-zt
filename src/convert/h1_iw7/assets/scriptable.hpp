#pragma once

#include <iw7/common/map_ents_builder.hpp>

#include <set>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace scriptable
		{
			using placement = zonetool::iw7::map_ents_builder::scriptable_placement;

			bool is_supported(const ScriptableInstance& instance);
			unsigned int dynent_count(const ScriptableMapEnts& source);
			std::vector<placement> dump(const clipMap_t* clipmap, const zonetool::iw7::MapEnts* ents, utils::memory::allocator& allocator);
			void dump_animation_tree(const std::string& map);
			const std::set<std::string>& animations();
			const std::set<std::string>& sound_aliases();
			void clear();
		}
	}
}
