#pragma once

namespace zonetool::iw8::converter::backport::animtree
{
	struct tree_port
	{
		std::unordered_map<std::string, std::unordered_set<std::string>> target_names;
		std::unordered_map<std::string, std::unordered_set<std::string>> source_names;
		std::unordered_map<std::string, std::string> source_text;
		std::set<std::string> written_trees;
		std::set<std::string> requested_anims;
	};

	bool needs_source_tree(const std::string& tree, const std::string& anim, const std::string& user);
	void request_anim(const std::string& anim);
	std::string use_source_tree(const std::string& tree);

	void dump_anim(XAnimParts* asset);
	void dump_scriptable(ScriptableDef* asset);
	void dump_net_const_strings(NetConstStrings* asset);
	void dump_pending();
}
