#include <std_include.hpp>
#include "../include.hpp"
#include "animtree.hpp"

#include <io/game_files.hpp>
#include <utils/compression.hpp>

namespace zonetool::iw8::converter::backport::animtree
{
	namespace
	{
		std::optional<tree_port> loaded_port;
		std::vector<ScriptableDef*> pending_scriptables;
		std::vector<NetConstStrings*> pending_tree_lists;
		std::unordered_set<std::string> zone_anims;

		std::unordered_set<std::string> anim_tree_names(const std::string& text)
		{
			std::unordered_set<std::string> names;
			std::string name;
			for (auto i = 0u; i < text.size(); ++i)
			{
				const auto c = text[i];
				if (c == '/' && i + 1 < text.size() && text[i + 1] == '/')
				{
					i = static_cast<unsigned>(std::min(text.find('\n', i), text.size()));
				}
				else if (std::isalnum(static_cast<unsigned char>(c)) || c == '_')
				{
					name += c;
					continue;
				}

				if (!name.empty())
				{
					names.insert(std::exchange(name, {}));
				}
			}

			if (!name.empty())
			{
				names.insert(name);
			}

			return names;
		}

		std::unordered_map<std::string, std::string> read_anim_trees()
		{
			std::unordered_map<std::string, std::string> trees;
			for (const auto* zone_name : {"common_mp", "common_base_mp", "common_core_mp", "common_br_mp"})
			{
				for_each_zone_asset(zone_name, ASSET_TYPE_RAWFILE, [&](void* header)
				{
					const auto* file = static_cast<const RawFile*>(header);
					const std::string_view name = file->name;
					if (!name.starts_with("animtrees/") || !name.ends_with(".atr") || !file->buffer)
					{
						return;
					}

					const auto tree = std::string(name.substr(10, name.size() - 14));
					trees[tree] = file->compressedLen > 0
						? utils::compression::zlib::decompress(std::string(file->buffer, file->compressedLen))
						: std::string(file->buffer, file->len);
				});
			}

			return trees;
		}

		tree_port& port()
		{
			if (loaded_port)
			{
				return *loaded_port;
			}

			auto& result = loaded_port.emplace();
			result.source_text = read_anim_trees();
			for (const auto& [tree, text] : result.source_text)
			{
				result.source_names[tree] = anim_tree_names(text);
			}

			auto previous_files = game_files::exchange(open_target_files());
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });
			for (const auto& [tree, text] : read_anim_trees())
			{
				result.target_names[tree] = anim_tree_names(text);
			}

			return result;
		}

		bool port_scriptable_anim(const std::string& tree, const XAnimParts* anim, const ScriptableDef* def)
		{
			if (!anim || !anim->name)
			{
				return false;
			}

			if (!needs_source_tree(tree, anim->name, def->name))
			{
				return false;
			}

			request_anim(anim->name);
			return true;
		}

		bool port_scriptable_events(const std::string& tree, const ScriptableEventDef* events, const unsigned int count, const ScriptableDef* def)
		{
			if (!events)
			{
				return false;
			}

			auto needs_port = false;
			for (auto i = 0u; i < count; ++i)
			{
				const auto& event = events[i];
				switch (event.type)
				{
				case Scriptable_EventType_Random:
					needs_port |= port_scriptable_events(tree, event.data.random.eventsA, event.data.random.eventACount, def);
					needs_port |= port_scriptable_events(tree, event.data.random.eventsB, event.data.random.eventBCount, def);
					break;
				case Scriptable_EventType_Animation:
					needs_port |= port_scriptable_anim(tree, event.data.animation.animation, def);
					break;
				case Scriptable_EventType_NoteTrack:
					if (event.data.noteTrack.noteTracks)
					{
						for (auto j = 0u; j < event.data.noteTrack.noteTrackCount; ++j)
						{
							const auto& note_track = event.data.noteTrack.noteTracks[j];
							needs_port |= port_scriptable_events(tree, note_track.events, note_track.numEvents, def);
						}
					}
					break;
				case Scriptable_EventType_ClientViewSelector:
					needs_port |= port_scriptable_events(tree, event.data.clientViewSelector.events1p, event.data.clientViewSelector.event1pCount, def);
					needs_port |= port_scriptable_events(tree, event.data.clientViewSelector.events3p, event.data.clientViewSelector.event3pCount, def);
					break;
				case Scriptable_EventType_TeamSelector:
					needs_port |= port_scriptable_events(tree, event.data.teamSelector.eventsPass, event.data.teamSelector.eventPassCount, def);
					needs_port |= port_scriptable_events(tree, event.data.teamSelector.eventsFail, event.data.teamSelector.eventFailCount, def);
					break;
				default:
					break;
				}
			}

			return needs_port;
		}

		bool port_scriptable_part(const std::string& tree, const ScriptablePartDef& part, const ScriptableDef* def)
		{
			auto needs_port = false;
			if (part.states)
			{
				for (auto i = 0u; i < part.numStates; ++i)
				{
					const auto& state = part.states[i].base;
					needs_port |= port_scriptable_events(tree, state.events, state.numEvents, def);
				}
			}

			if (part.childParts)
			{
				for (auto i = 0u; i < part.numChildParts; ++i)
				{
					needs_port |= port_scriptable_part(tree, part.childParts[i], def);
				}
			}

			return needs_port;
		}

		void port_scriptable(ScriptableDef* def)
		{
			if (!(def->flags & SCRIPTABLE_DEF_FLAG_ANIM_TREE) || !def->animationTreeName || !def->parts)
			{
				return;
			}

			const std::string tree = SL_ConvertToString(def->animationTreeName);
			auto needs_port = false;
			for (auto i = 0u; i < def->numParts; ++i)
			{
				needs_port |= port_scriptable_part(tree, def->parts[i], def);
			}

			if (needs_port)
			{
				def->animationTreeName = static_cast<scr_string_t>(SL_GetString(use_source_tree(tree).data()));
			}
		}

		void dump_tree_lists()
		{
			const auto& written_trees = port().written_trees;
			if (!written_trees.empty() && pending_tree_lists.empty())
			{
				ZONETOOL_WARNING("Zone has no anim tree net const strings for %zu 1.67 anim trees", written_trees.size());
			}

			utils::memory::allocator allocator;
			for (auto* asset : pending_tree_lists)
			{
				std::vector<const char*> strings(asset->stringList, asset->stringList + asset->entryCount);
				for (const auto& tree : written_trees)
				{
					strings.emplace_back(allocator.duplicate_string("backport_" + tree));
				}

				auto converted = *asset;
				converted.entryCount = static_cast<unsigned int>(strings.size());
				converted.stringList = strings.data();
				zonetool::iw8::net_const_strings::dump(&converted);
			}
		}

		void dump_requested_anims()
		{
			auto remaining = port().requested_anims;
			std::erase_if(remaining, [](const std::string& name) { return zone_anims.contains(name); });
			for (const auto* zone_name : {"common_mp", "common_base_mp", "common_core_mp", "common_br_mp", "global_mp"})
			{
				if (remaining.empty())
				{
					return;
				}

				for_each_zone_asset(zone_name, ASSET_TYPE_XANIMPARTS, [&](void* header)
				{
					const auto* anim = static_cast<const XAnimParts*>(header);
					if (remaining.erase(anim->name))
					{
						zonetool::iw8::dump_asset(ASSET_TYPE_XANIMPARTS, header);
						add_csv_row("xanim", anim->name);
						ZONETOOL_INFO("xanim \"%s\" comes from 1.67 \"%s\"", anim->name, zone_name);
					}
				});
			}

			for (const auto& name : remaining)
			{
				ZONETOOL_WARNING("xanim \"%s\" is not in the 1.67 common zones", name.data());
			}
		}
	}

	bool needs_source_tree(const std::string& tree, const std::string& anim, const std::string& user)
	{
		auto& trees = port();
		const auto target = trees.target_names.find(tree);
		if (target == trees.target_names.end() || target->second.contains(anim))
		{
			return false;
		}

		const auto source = trees.source_names.find(tree);
		if (source == trees.source_names.end() || !source->second.contains(anim))
		{
			ZONETOOL_WARNING("\"%s\" uses animation \"%s\" that anim tree \"%s\" does not have", user.data(), anim.data(), tree.data());
			return false;
		}

		return true;
	}

	void request_anim(const std::string& anim)
	{
		port().requested_anims.insert(anim);
	}

	std::string use_source_tree(const std::string& tree)
	{
		auto& trees = port();
		const auto name = "backport_" + tree;
		if (trees.written_trees.insert(tree).second)
		{
			const auto& text = trees.source_text.at(tree);
			const auto file_name = "animtrees/" + name + ".atr";

			RawFile file{};
			file.name = file_name.data();
			file.len = static_cast<int>(text.size());
			file.buffer = text.data();
			zonetool::iw8::rawfile::dump(&file);
			add_csv_row("rawfile", file_name);
			ZONETOOL_INFO("Anim tree \"%s\" uses the 1.67 tree as \"%s\"", tree.data(), name.data());
		}

		return name;
	}

	void dump_anim(XAnimParts* asset)
	{
		zone_anims.insert(asset->name);
		zonetool::iw8::dump_asset(ASSET_TYPE_XANIMPARTS, asset);
	}

	void dump_scriptable(ScriptableDef* asset)
	{
		pending_scriptables.emplace_back(asset);
	}

	void dump_net_const_strings(NetConstStrings* asset)
	{
		if (asset->stringType == NETCONSTSTRINGTYPE_ATR)
		{
			pending_tree_lists.emplace_back(asset);
			return;
		}

		zonetool::iw8::net_const_strings::dump(asset);
	}

	void dump_pending()
	{
		const auto scriptables = std::exchange(pending_scriptables, {});
		for (auto* asset : scriptables)
		{
			port_scriptable(asset);
			zonetool::iw8::dump_asset(ASSET_TYPE_SCRIPTABLE, asset);
		}

		if (loaded_port)
		{
			dump_tree_lists();
			dump_requested_anims();
		}
		else
		{
			for (auto* asset : pending_tree_lists)
			{
				zonetool::iw8::net_const_strings::dump(asset);
			}
		}

		pending_tree_lists.clear();
		zone_anims.clear();
		loaded_port.reset();
	}
}
