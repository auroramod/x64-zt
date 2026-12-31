#pragma once

#include "include.hpp"

#include <map>
#include <set>

#include <xsk/gsc/engine/iw7.hpp>

namespace zonetool::convert::h1_iw7::script_translator
{
	struct function_name
	{
		std::string path;
		std::string name;

		auto operator<=>(const function_name&) const = default;
	};

	struct counterpart
	{
		std::string_view source;
		std::string_view target;
		std::vector<std::string_view> functions;
	};

	struct material_argument
	{
		std::string_view function;
		std::size_t index;
	};

	enum class link_kind
	{
		builtin,
		counterpart,
		translated,
		generated,
		missing,
	};

	struct link
	{
		link_kind kind;
		function_name target;
	};

	enum class verdict
	{
		keep,
		drop,
		fail,
	};

	struct source_script
	{
		xsk::gsc::program::ptr tree;
		std::map<std::string, xsk::gsc::decl_function*> functions;
	};

	struct translation
	{
		std::string source;
		std::string untranslated;
		std::set<std::string> animations;
		std::set<std::string> models;
		std::set<std::string> sounds;
		std::set<std::string> materials;
		std::set<std::string> strings;
		std::set<std::string> hints;
	};

	translation translate(const std::string& map);
}
